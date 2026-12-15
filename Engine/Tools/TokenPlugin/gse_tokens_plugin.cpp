#include "gcc-plugin.h"
#include "plugin-version.h"
#include "coretypes.h"
#include "tree.h"
#include "intl.h"
#include "stringpool.h"
#include "cp/cp-tree.h"
#include "cp/name-lookup.h"
#include "hash-set.h"
#include "hash-map.h"
#include <stdarg.h>
#include <dirent.h>
#include <sys/stat.h>

int plugin_is_GPL_compatible;

static FILE *g_out = nullptr;
static const char *g_roots[8] = {};
static size_t g_root_lens[8] = {};
static size_t g_root_count = 0;
static hash_set<tree> *g_walked = nullptr;
static hash_set<tree> *g_visited_ns = nullptr;
static hash_set<tree> *g_emitted = nullptr;
static hash_set<tree> *g_emitted_defs = nullptr;
static tree g_scope = nullptr;
static tree g_function = nullptr;
static tree g_class_context = nullptr;
static auto_vec<tree, 32> *g_local_decls = nullptr;
static location_t g_use_anchor = UNKNOWN_LOCATION;
static char *g_src = nullptr;
static long g_src_len = 0;
static auto_vec<long> *g_src_lines = nullptr;
static hash_map<tree, tree> *g_lexical_ns = nullptr;
static hash_map<tree, auto_vec<tree> *> *g_name_sweep = nullptr;
static hash_map<tree, auto_vec<tree> *> *g_name_precise = nullptr;
static hash_set<tree> *g_name_local = nullptr;
static hash_map<tree, auto_vec<tree> *> *g_name_files = nullptr;
static hash_map<tree, tree> *g_unit_of_file = nullptr;
static hash_set<tree> *g_file_identifiers = nullptr;

static constexpr size_t module_name_capacity = 128;

/* Per-line fprintf was half the plugin's index-mode cost (stream lock +
   format parse per call).  All token output goes through this buffer instead;
   only %d and %s exist in the emission formats.  */
static char g_out_buffer[1 << 14];
static int g_out_length = 0;

static void out_flush() {
	if (g_out_length > 0) {
		fwrite(g_out_buffer, 1, (size_t)g_out_length, g_out ? g_out : stderr);
		g_out_length = 0;
	}
}

static void out_reserve(int needed) {
	if (g_out_length + needed > (int)sizeof(g_out_buffer)) {
		out_flush();
	}
}

static void out_char(char c) {
	out_reserve(1);
	g_out_buffer[g_out_length++] = c;
}

static void out_str(const char *s) {
	const size_t n = strlen(s);
	if (n >= sizeof(g_out_buffer)) {
		out_flush();
		fwrite(s, 1, n, g_out ? g_out : stderr);
		return;
	}
	out_reserve((int)n);
	memcpy(g_out_buffer + g_out_length, s, n);
	g_out_length += (int)n;
}

static void out_int(int v) {
	char digits[16];
	int count = 0;
	unsigned magnitude = v < 0 ? 0u - (unsigned)v : (unsigned)v;
	do {
		digits[count++] = (char)('0' + magnitude % 10u);
		magnitude /= 10u;
	} while (magnitude);
	out_reserve(count + 1);
	if (v < 0) {
		g_out_buffer[g_out_length++] = '-';
	}
	while (count > 0) {
		g_out_buffer[g_out_length++] = digits[--count];
	}
}

static void out_printf(const char *fmt, ...) {
	va_list args;
	va_start(args, fmt);
	for (const char *p = fmt; *p; ++p) {
		if (*p != '%') {
			out_char(*p);
			continue;
		}
		++p;
		if (*p == 'd') {
			out_int(va_arg(args, int));
		}
		else if (*p == 's') {
			out_str(va_arg(args, const char *));
		}
		else {
			gcc_unreachable();
		}
	}
	va_end(args);
}

static void record_lexical_namespace(tree decl) {
	if (!decl || !DECL_P(decl) || !scope_chain || !current_namespace) {
		return;
	}
	if (!g_lexical_ns) {
		g_lexical_ns = new hash_map<tree, tree>();
	}
	g_lexical_ns->put(decl, current_namespace);
}

static tree lexical_namespace_of(tree decl) {
	if (g_lexical_ns) {
		if (tree *slot = g_lexical_ns->get(decl)) {
			return *slot;
		}
	}
	return global_namespace;
}

static bool ensure_source();
static bool qual_ident_char(char c);

struct cached_file {
	char *path;
	char *data;
	long len;
	auto_vec<long> *line_starts;
};

static auto_vec<cached_file, 16> *g_files = nullptr;

static bool g_index_only = false;
static bool g_audit = false;
static bool g_complete = false;

enum class source_token_kind {
	identifier,
	scope,
	left_brace,
	right_brace,
	semicolon,
	left_paren,
	right_paren,
	comma,
	less,
	greater,
	other
};

struct source_token {
	source_token_kind kind = source_token_kind::other;
	long start = 0;
	long finish = 0;
	int line = 0;
	int column = 0;
	int byte_column = 0;
	int pair = -1;
	bool binding_scope = false;
	bool placeholder_decl = false;
	tree ident = NULL_TREE;
};

/* Dedupe keys pack (line, column, length) injectively: line maps far past any
   real file and the line table caps columns well below 16 bits.  */
struct token_span_hash : int_hash<uint64_t, 0> {
	static hashval_t hash(uint64_t v) { return (hashval_t)((v ^ (v >> 32)) * 0x9E3779B9u); }
};

static uint64_t token_span_key(int line, int column, int length) {
	return ((uint64_t)(uint32_t)line << 32) | ((uint64_t)(uint16_t)column << 16) | (uint16_t)length;
}

static auto_vec<source_token, 256> *g_source_tokens = nullptr;
static hash_set<uint64_t, false, token_span_hash> *g_emitted_qualifiers = nullptr;

static tree walk_cb(tree *tp, int *walk_subtrees, void *);
static void walk_fn_body(tree fndecl);
static tree body_walk_identity(tree fndecl);
static void process_type_decl(tree d);
static bool is_coroutine_actor(tree fndecl);
static void complete_function(tree fndecl, tree body);

/* walk_tree_without_duplicates allocates a fresh visited-set per call, and
   walk_cb re-roots a walk at every located expression node.  Pool the sets by
   recursion depth instead: each call still gets its own empty dedup domain,
   so traversal (and output) is unchanged, only the allocation churn goes.  */
static auto_vec<hash_set<tree> *, 8> *g_walk_psets = nullptr;
static unsigned g_walk_depth = 0;

static void walk_expr_tree(tree *tp) {
	if (!g_walk_psets) {
		g_walk_psets = new auto_vec<hash_set<tree> *, 8>();
	}
	if (g_walk_psets->length() <= g_walk_depth) {
		g_walk_psets->safe_push(new hash_set<tree>());
	}
	hash_set<tree> *pset = (*g_walk_psets)[g_walk_depth];
	pset->empty();
	++g_walk_depth;
	walk_tree(tp, walk_cb, nullptr, pset);
	--g_walk_depth;
}

static char ascii_lower(char c) {
	return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static bool same_file(const char *a, const char *b) {
	if (!a || !b) return false;
	for (;; ++a, ++b) {
		char ca = (*a == '\\') ? '/' : ascii_lower(*a);
		char cb = (*b == '\\') ? '/' : ascii_lower(*b);
		if (ca != cb) return false;
		if (!ca) return true;
	}
}

/* expand_location file names are interned in the line table, so a small
   pointer-keyed memo skips the char-by-char path comparison on the hot
   emission gates without changing any result.  */
static bool same_file_as_main(const char *file) {
	if (!file || !main_input_filename) return false;
	static const char *keys[4] = {};
	static bool vals[4] = {};
	static unsigned next = 0;
	for (unsigned i = 0; i < 4; ++i) {
		if (keys[i] == file) return vals[i];
	}
	const bool result = same_file(file, main_input_filename);
	keys[next] = file;
	vals[next] = result;
	next = (next + 1) & 3;
	return result;
}

static bool segment_equals(const char *segment, size_t length, const char *name) {
	if (strlen(name) != length) return false;
	for (size_t i = 0; i < length; ++i) {
		if (ascii_lower(segment[i]) != name[i]) return false;
	}
	return true;
}

static bool skipped_path_segment(const char *segment, size_t length, bool at_root) {
	static const char *names[] = {
		".generated", "out", ".git", ".vs", ".vscode", ".claude", "vcpkg",
		".gcc-ci-build", "build", "node_modules", ".cache"
	};
	if (at_root && segment_equals(segment, length, "external")) return true;
	for (const char *name : names) {
		if (segment_equals(segment, length, name)) return true;
	}
	return false;
}

static bool under_root(const char *file);

static bool under_root_cached(const char *file) {
	if (!file || !g_root_count) return false;
	static const char *keys[256] = {};
	static bool vals[256] = {};
	const unsigned slot = (unsigned)(((uintptr_t)file * 2654435761u) >> 20) & 255;
	if (keys[slot] == file) return vals[slot];
	const bool result = under_root(file);
	keys[slot] = file;
	vals[slot] = result;
	return result;
}

static bool main_file_under_root() {
	static int cached = -1;
	if (cached < 0) {
		cached = under_root(main_input_filename) ? 1 : 0;
	}
	return cached == 1;
}

static tree path_key(const char *path) {
	if (!path) return NULL_TREE;
	char buffer[4096];
	size_t i = 0;
	for (; path[i] && i + 1 < sizeof(buffer); ++i) {
		const char c = path[i];
		buffer[i] = c == 92 ? '/' : ascii_lower(c);
	}
	buffer[i] = 0;
	return get_identifier(buffer);
}

static bool under_one_root(const char *file, const char *root, size_t root_len) {
	for (size_t i = 0; i < root_len; ++i) {
		char a = file[i];
		if (!a) return false;
		if (a == '\\') a = '/';
		char b = root[i];
		if (b == '\\') b = '/';
		if (ascii_lower(a) != ascii_lower(b)) return false;
	}
	if (root_len > 0 && root[root_len - 1] != '/' && root[root_len - 1] != '\\' && file[root_len] != '/' && file[root_len] != '\\' && file[root_len] != 0) {
		return false;
	}
	const char *segment = file + root_len;
	bool at_root = true;
	while (*segment) {
		while (*segment == '/' || *segment == '\\') ++segment;
		const char *end = segment;
		while (*end && *end != '/' && *end != '\\') ++end;
		if (skipped_path_segment(segment, (size_t)(end - segment), at_root)) return false;
		at_root = false;
		segment = end;
	}
	return true;
}

static bool under_root(const char *file) {
	if (!file) return false;
	for (size_t i = 0; i < g_root_count; ++i) {
		if (under_one_root(file, g_roots[i], g_root_lens[i])) return true;
	}
	return false;
}

static cached_file *get_cached_file(const char *path) {
	if (!path) return nullptr;
	static const char *keys[256] = {};
	static int vals[256] = {};
	if (!g_files) g_files = new auto_vec<cached_file, 16>();
	const unsigned slot = (unsigned)(((uintptr_t)path * 2654435761u) >> 20) & 255;
	if (keys[slot] == path) return &(*g_files)[vals[slot]];
	for (unsigned i = 0; i < g_files->length(); ++i) {
		if (same_file((*g_files)[i].path, path)) {
			keys[slot] = path;
			vals[slot] = (int)i;
			return &(*g_files)[i];
		}
	}
	cached_file entry{ xstrdup(path), nullptr, 0, nullptr };
	if (same_file_as_main(path) && ensure_source()) {
		entry.data = g_src;
		entry.len = g_src_len;
	}
	else if (FILE *f = fopen(path, "rb")) {
		fseek(f, 0, SEEK_END);
		const long n = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (n > 0) {
			entry.data = (char *)xmalloc(n + 1);
			entry.len = (long)fread(entry.data, 1, n, f);
			entry.data[entry.len] = 0;
		}
		fclose(f);
	}
	g_files->safe_push(entry);
	keys[slot] = path;
	vals[slot] = (int)g_files->length() - 1;
	return &g_files->last();
}

static const char *file_line(const char *path, int line, int *out_len) {
	*out_len = 0;
	if (line <= 0) return nullptr;
	cached_file *cf = get_cached_file(path);
	if (!cf || !cf->data) return nullptr;
	if (!cf->line_starts) {
		cf->line_starts = new auto_vec<long>();
		cf->line_starts->safe_push(0);
		for (long i = 0; i < cf->len; ++i)
			if (cf->data[i] == '\n') cf->line_starts->safe_push(i + 1);
	}
	if (line - 1 >= (int)cf->line_starts->length()) return nullptr;
	const long start = (*cf->line_starts)[line - 1];
	const long stop = line < (int)cf->line_starts->length() ? (*cf->line_starts)[line] : cf->len;
	const char *p = cf->data + start;
	int n = (int)(stop - start);
	while (n > 0 && (p[n - 1] == '\n' || p[n - 1] == '\r')) --n;
	*out_len = n;
	return p;
}

static int name_byte_column(const char *file, int line, int start_col, const char *name, int name_len) {
	if (!file || !name || name_len <= 0 || line <= 0 || start_col <= 0) return start_col;
	int n = 0;
	const char *p = file_line(file, line, &n);
	if (!p) return start_col;
	const int from = start_col - 1 <= n ? start_col - 1 : 0;
	for (int i = from; i + name_len <= n; ++i) {
		if (strncmp(p + i, name, name_len) != 0) continue;
		if (i > 0 && qual_ident_char(p[i - 1])) continue;
		if (i + name_len < n && qual_ident_char(p[i + name_len])) continue;
		if (i + name_len + 1 < n && p[i + name_len] == ':' && p[i + name_len + 1] == ':') continue;
		return i + 1;
	}
	return start_col;
}

static const char *kind_of(tree t) {
	switch (TREE_CODE(t)) {
		case VAR_DECL: {
			tree ctx = DECL_CONTEXT(t);
			if (!ctx || TREE_CODE(ctx) == NAMESPACE_DECL || TREE_CODE(ctx) == TRANSLATION_UNIT_DECL)
				return "global";
			return "variable";
		}
		case PARM_DECL: return DECL_TEMPLATE_PARM_P(t) ? "type" : "parameter";
		case FUNCTION_DECL: return "function";
		case FIELD_DECL: return "member";
		case TYPE_DECL: return "type";
		case CONST_DECL: return "enum_member";
		case NAMESPACE_DECL: return "name_space";
		default: return nullptr;
	}
}

static int ident_len(tree decl) {
	tree id = DECL_NAME(decl);
	if (id && TREE_CODE(id) == IDENTIFIER_NODE) return (int)IDENTIFIER_LENGTH(id);
	return 0;
}

/* Locations are append-only in the line table, so an expansion never changes
   once computed; a direct-mapped memo is exact.  Key 0 is the empty-slot
   marker, which is why UNKNOWN_LOCATION bypasses the cache.  */
static location_t g_expand_keys[2048];
static expanded_location g_expand_vals[2048];

static expanded_location expand_cached(location_t loc) {
	if (loc == UNKNOWN_LOCATION) {
		return expand_location(loc);
	}
	const unsigned slot = ((unsigned)loc * 2654435761u) >> 21;
	if (g_expand_keys[slot] == loc) {
		return g_expand_vals[slot];
	}
	const expanded_location xl = expand_location(loc);
	g_expand_keys[slot] = loc;
	g_expand_vals[slot] = xl;
	return xl;
}

static bool in_main_file(location_t loc) {
	if (loc == UNKNOWN_LOCATION || !main_input_filename) return false;
	expanded_location xl = expand_cached(loc);
	return xl.file && same_file_as_main(xl.file);
}

static bool expand_main(location_t loc, expanded_location *out) {
	if (loc == UNKNOWN_LOCATION || !main_input_filename) return false;
	*out = expand_cached(loc);
	return out->file && same_file_as_main(out->file);
}

static void emit(location_t loc, const char *kind, int len) {
	if (g_index_only) return;
	if (!kind || len <= 0) return;
	expanded_location xl;
	if (!expand_main(loc, &xl)) return;
	if (xl.line <= 0 || xl.column <= 0) return;
	out_printf("GSETOK\t%d\t%d\t%d\t%s\n", xl.line, xl.column, len, kind);
}

static void emit_at_name(location_t loc, const char *kind, tree id);
static void emit_ref(location_t use_loc, tree decl, int len);
static void note_decl_origin(tree decl);
static void emit_auto_ref(tree decl);

static void emit_decl(tree d, location_t loc) {
	if (!d || !DECL_P(d) || DECL_ARTIFICIAL(d)) return;
	if (TREE_CODE(d) == FUNCTION_DECL && (DECL_CONSTRUCTOR_P(d) || DECL_DESTRUCTOR_P(d))) {
		tree ctx = DECL_CONTEXT(d);
		tree ctx_name = ctx && TYPE_P(ctx) && TYPE_NAME(ctx) ? DECL_NAME(TYPE_NAME(ctx)) : NULL_TREE;
		emit_at_name(loc, "type", ctx_name);
		return;
	}
	emit_at_name(loc, kind_of(d), DECL_NAME(d));
	emit_ref(loc, d, ident_len(d));
	if (loc == DECL_SOURCE_LOCATION(d)) {
		emit_auto_ref(d);
	}
}

static bool source_spelled_name(tree id) {
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) return false;
	const char *s = IDENTIFIER_POINTER(id);
	return s[0] != '_' && s[0] != '.' && s[0] != '<' && !strchr(s, ' ');
}

static void emit_type(tree d) {
	if (!d || TREE_CODE(d) != TYPE_DECL || DECL_SELF_REFERENCE_P(d)) return;
	tree type = TREE_TYPE(d);
	if (type && TYPE_P(type) && LAMBDA_TYPE_P(type)) return;
	tree id = DECL_NAME(d);
	if (!source_spelled_name(id)) return;
	emit_at_name(DECL_SOURCE_LOCATION(d), "type", id);
}

static void walk_fn_default_args(tree decl) {
	if (decl && TREE_CODE(decl) == TEMPLATE_DECL) decl = DECL_TEMPLATE_RESULT(decl);
	if (!decl || TREE_CODE(decl) != FUNCTION_DECL) return;
	tree fntype = TREE_TYPE(decl);
	if (!fntype || (TREE_CODE(fntype) != FUNCTION_TYPE && TREE_CODE(fntype) != METHOD_TYPE)) return;
	for (tree a = TYPE_ARG_TYPES(fntype); a && a != void_list_node; a = TREE_CHAIN(a)) {
		tree def = TREE_PURPOSE(a);
		if (def && !DECL_P(def) && TREE_CODE(def) != DEFERRED_PARSE) walk_expr_tree(&def);
	}
}

static void emit_template_params(tree tmpl) {
	if (g_index_only) return;
	if (!tmpl || TREE_CODE(tmpl) != TEMPLATE_DECL || !in_main_file(DECL_SOURCE_LOCATION(tmpl))) return;
	tree parms = DECL_TEMPLATE_PARMS(tmpl);
	if (!parms) return;
	tree vec = TREE_VALUE(parms);
	if (!vec || TREE_CODE(vec) != TREE_VEC) return;
	for (int i = 0; i < TREE_VEC_LENGTH(vec); ++i) {
		tree e = TREE_VEC_ELT(vec, i);
		tree p = e ? TREE_VALUE(e) : NULL_TREE;
		if (!p || !DECL_P(p)) continue;
		tree id = DECL_NAME(p);
		if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) continue;
		const char *s = IDENTIFIER_POINTER(id);
		if (s[0] != '_' && s[0] != '.' && !strchr(s, ' ')) {
			const char *kind = TREE_CODE(p) == TEMPLATE_DECL ? "type" : kind_of(p);
			emit_at_name(DECL_SOURCE_LOCATION(p), kind, id);
		}
	}
}

static void print_qualified_prefix(tree decl);

static bool function_definition_p(tree decl) {
	return decl && TREE_CODE(decl) == FUNCTION_DECL && DECL_INITIAL(decl);
}

static void emit_concept(tree cdecl) {
	if (!cdecl) return;
	tree id = DECL_NAME(cdecl);
	if (!source_spelled_name(id)) return;
	emit_at_name(DECL_SOURCE_LOCATION(cdecl), "type", id);
	const char *s = IDENTIFIER_POINTER(id);
	expanded_location xl;
	if (expand_main(DECL_SOURCE_LOCATION(cdecl), &xl) && xl.line > 0 && xl.column > 0) {
		FILE *out = g_out ? g_out : stderr;
		out_printf("GSESYM\t%s\tconcept_decl\t%s\t%d\t%d\t", s, xl.file, xl.line, xl.column);
		print_qualified_prefix(cdecl);
		out_str(s);
		out_str("\t\tdefinition\n");
	}
}

static const char *sym_kind_of(tree d) {
	switch (TREE_CODE(d)) {
		case FUNCTION_DECL: return "function";
		case NAMESPACE_DECL: return "name_space";
		case FIELD_DECL: return "member";
		case CONST_DECL: return "enum_member";
		case VAR_DECL: return "variable";
		case TYPE_DECL: {
			tree t = TREE_TYPE(d);
			if (t && TREE_CODE(t) == ENUMERAL_TYPE) return "enumeration";
			return "type";
		}
		default: return nullptr;
	}
}

static bool real_type_decl(tree decl) {
	if (TREE_CODE(decl) != TYPE_DECL || DECL_SELF_REFERENCE_P(decl)) return false;
	tree t = TREE_TYPE(decl);
	return t && TYPE_P(t) && TYPE_NAME(t) == decl && (RECORD_OR_UNION_TYPE_P(t) || TREE_CODE(t) == ENUMERAL_TYPE);
}

static void emit_sym(tree decl) {
	if (!decl || !DECL_P(decl)) return;
	if (DECL_ARTIFICIAL(decl) && !real_type_decl(decl)) return;
	const bool is_definition = function_definition_p(decl);
	if (is_definition) {
		if (g_emitted_defs && g_emitted_defs->add(decl)) return;
	}
	else if (g_emitted && g_emitted->add(decl)) return;
	const char *kind = sym_kind_of(decl);
	if (!kind) return;
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) return;
	const char *name = IDENTIFIER_POINTER(id);
	if (name[0] == '_' || name[0] == '.' || strchr(name, ' ')) return;
	location_t loc = DECL_SOURCE_LOCATION(decl);
	expanded_location xl;
	if (!expand_main(loc, &xl)) return;
	if (xl.line <= 0 || xl.column <= 0) return;
	const int def_col = name_byte_column(xl.file, xl.line, xl.column, name, (int)IDENTIFIER_LENGTH(id));
	out_printf("GSESYM\t%s\t%s\t%s\t%d\t%d\t", name, kind, xl.file, xl.line, def_col);
	print_qualified_prefix(decl);
	out_str(name);
	out_str("\t\t");
	out_str(is_definition ? "definition" : "declaration");
	out_char('\n');
}

static void print_qualified_prefix(tree decl) {
	const char *stack[32];
	int n = 0;
	tree ctx = DECL_CONTEXT(decl);
	while (ctx && n < 32) {
		if (TREE_CODE(ctx) == NAMESPACE_DECL) {
			if (ctx == global_namespace) break;
			tree id = DECL_NAME(ctx);
			if (id && TREE_CODE(id) == IDENTIFIER_NODE) {
				const char *s = IDENTIFIER_POINTER(id);
				if (!(IDENTIFIER_LENGTH(id) >= 2 && s[0] == '_' && s[1] == '_'))
					stack[n++] = s;
			}
			ctx = DECL_CONTEXT(ctx);
		} else if (TYPE_P(ctx)) {
			tree tn = TYPE_NAME(ctx);
			if (!tn || TREE_CODE(tn) != TYPE_DECL) break;
			tree id = DECL_NAME(tn);
			if (id && TREE_CODE(id) == IDENTIFIER_NODE) {
				const char *s = IDENTIFIER_POINTER(id);
				if (!(IDENTIFIER_LENGTH(id) >= 2 && s[0] == '_' && s[1] == '_'))
					stack[n++] = s;
			}
			ctx = DECL_CONTEXT(tn);
		} else {
			break;
		}
	}
	for (int i = n - 1; i >= 0; --i) {
		out_str(stack[i]);
		out_str("::");
	}
}

static void out_str_sanitized(const char *s) {
	for (const char *p = s; *p; ++p) {
		if (*p == '@') {
			const char *q = p + 1;
			while (*q == '.' || *q == '_' || (*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9')) {
				++q;
			}
			p = q - 1;
			continue;
		}
		const char c = *p;
		out_char(c == '\t' || c == '\n' || c == '\r' ? ' ' : c);
	}
}

static void emit_decl_type(tree decl) {
	const enum tree_code code = TREE_CODE(decl);
	if (code != VAR_DECL && code != FIELD_DECL && code != PARM_DECL) return;
	tree type = TREE_TYPE(decl);
	if (!type || !TYPE_P(type)) return;
	const char *s = type_as_string(type, TFF_SCOPE);
	if (s) out_str_sanitized(s);
}

static tree collapsed_constant(tree value) {
	for (int guard = 0; value && TREE_CODE(value) == CONSTRUCTOR && CONSTRUCTOR_NELTS(value) == 1 && guard < 8; ++guard) {
		value = CONSTRUCTOR_ELT(value, 0)->value;
	}
	return value;
}

static void emit_decl_value(tree decl) {
	if (!decl || TREE_CODE(decl) != VAR_DECL || !decl_constant_var_p(decl)) return;
	tree value = collapsed_constant(DECL_INITIAL(decl));
	if (!value || !TREE_CONSTANT(value)) return;
	const char *s = expr_as_string(value, TFF_SCOPE);
	if (!s || !*s) return;
	char text[160];
	int length = 0;
	while (s[length] && length < (int)sizeof(text) - 4) {
		text[length] = s[length];
		++length;
	}
	if (s[length]) {
		text[length++] = '.';
		text[length++] = '.';
		text[length++] = '.';
	}
	text[length] = '\0';
	out_char('\t');
	out_str_sanitized(text);
}

static void emit_ref_at(const char *use_file, int use_line, int use_column, tree decl, int len) {
	if (!decl || !DECL_P(decl) || len <= 0) return;
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE) return;
	const char *name = IDENTIFIER_POINTER(id);
	if (use_file && main_input_filename && strcmp(use_file, main_input_filename) == 0) {
		note_decl_origin(decl);
	}
	if (name[0] == '_' || name[0] == '.' || strchr(name, ' ')) return;
	if (!use_file || use_line <= 0 || use_column <= 0 || !under_root_cached(use_file)) return;
	expanded_location dx = expand_cached(DECL_SOURCE_LOCATION(decl));
	if (!dx.file || dx.line <= 0 || dx.column <= 0) return;
	const int def_col = name_byte_column(dx.file, dx.line, dx.column, name, (int)IDENTIFIER_LENGTH(id));
	out_printf("GSEREF\t%s\t%d\t%d\t%d\t%s\t%s\t%d\t%d\t", use_file, use_line, use_column, len, name, dx.file, dx.line, def_col);
	print_qualified_prefix(decl);
	out_str(name);
	out_str("\t\t");
	emit_decl_type(decl);
	emit_decl_value(decl);
	out_char('\n');
}

static void emit_ref(location_t use_loc, tree decl, int len) {
	if (!decl || !DECL_P(decl) || len <= 0 || use_loc == UNKNOWN_LOCATION) return;
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE) return;
	const char *name = IDENTIFIER_POINTER(id);
	expanded_location ux = expand_cached(use_loc);
	if (!ux.file || ux.line <= 0 || ux.column <= 0) return;
	const int use_column = name_byte_column(ux.file, ux.line, ux.column, name, len);
	emit_ref_at(ux.file, ux.line, use_column, decl, len);
}

static bool locate_name(location_t loc, const char *name, int len, int *out_line, int *out_col);

static void emit_call_ref(location_t caret, tree decl, int fallback_len) {
	if (!decl || !DECL_P(decl)) {
		return;
	}
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) {
		return;
	}
	const char *name = IDENTIFIER_POINTER(id);
	const int len = (int)IDENTIFIER_LENGTH(id);
	int line = 0;
	int column = 0;
	if (locate_name(caret, name, len, &line, &column)) {
		emit_ref_at(main_input_filename, line, column, decl, len);
	}
	else {
		emit_ref(caret, decl, fallback_len);
	}
}

static tree enclosing_namespace(tree decl) {
	tree ctx = decl ? DECL_CONTEXT(decl) : NULL_TREE;
	while (ctx) {
		if (TREE_CODE(ctx) == NAMESPACE_DECL) return ctx;
		if (TREE_CODE(ctx) == TRANSLATION_UNIT_DECL) return global_namespace;
		if (TYPE_P(ctx)) {
			tree tn = TYPE_NAME(ctx);
			ctx = tn ? DECL_CONTEXT(tn) : NULL_TREE;
		} else if (DECL_P(ctx)) {
			ctx = DECL_CONTEXT(ctx);
		} else {
			return NULL_TREE;
		}
	}
	return NULL_TREE;
}

static tree declaration_template(tree decl) {
	if (!decl || !DECL_P(decl)) {
		return NULL_TREE;
	}
	if (TREE_CODE(decl) == TEMPLATE_DECL) {
		return decl;
	}
	if ((TREE_CODE(decl) == FUNCTION_DECL || TREE_CODE(decl) == VAR_DECL)
		&& DECL_LANG_SPECIFIC(decl) && DECL_TEMPLATE_INFO(decl)) {
		return DECL_TI_TEMPLATE(decl);
	}
	return NULL_TREE;
}

static bool declarations_match(tree left, tree right) {
	if (left == right) {
		return true;
	}
	tree left_template = declaration_template(left);
	tree right_template = declaration_template(right);
	if (left_template && left_template == right_template) {
		return true;
	}
	if (left_template && DECL_TEMPLATE_RESULT(left_template) == right) {
		return true;
	}
	if (right_template && DECL_TEMPLATE_RESULT(right_template) == left) {
		return true;
	}
	return false;
}

static bool overload_contains(tree binding, tree decl) {
	if (!binding) {
		return false;
	}
	if (declarations_match(binding, decl)) {
		return true;
	}
	if (TREE_CODE(binding) == OVERLOAD || TREE_CODE(binding) == FUNCTION_DECL) {
		for (ovl_iterator it(binding); it; ++it) {
			if (declarations_match(*it, decl)) {
				return true;
			}
		}
	}
	return false;
}

static tree class_binding(tree name_id) {
	tree context = g_function ? DECL_CONTEXT(g_function) : g_class_context;
	for (int depth = 0; context && depth < 32; ++depth) {
		if (TYPE_P(context)) {
			if (CLASS_TYPE_P(context)) {
				tree binding = lookup_member(context, name_id, 0, false, tf_none);
				// The injected-class-name is declared at the class's opening brace and denotes the
				// same class the enclosing scope already binds, so keep looking outwards and land on
				// the declaration the source actually spells.
				if (binding && !(TREE_CODE(binding) == TYPE_DECL && DECL_SELF_REFERENCE_P(binding))) {
					return binding;
				}
			}
			tree name = TYPE_NAME(context);
			context = name && DECL_P(name) ? DECL_CONTEXT(name) : TYPE_CONTEXT(context);
		}
		else if (DECL_P(context)) {
			context = DECL_CONTEXT(context);
		}
		else {
			break;
		}
	}
	return NULL_TREE;
}

static bool qual_ident_char(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static bool ensure_source() {
	if (!g_src && main_input_filename) {
		FILE *f = fopen(main_input_filename, "rb");
		if (f) {
			fseek(f, 0, SEEK_END);
			g_src_len = ftell(f);
			fseek(f, 0, SEEK_SET);
			if (g_src_len > 0) {
				g_src = (char *)xmalloc(g_src_len + 1);
				g_src_len = (long)fread(g_src, 1, g_src_len, f);
				g_src[g_src_len] = 0;
			}
			fclose(f);
		}
	}
	return g_src != nullptr;
}

static bool source_identifier_start(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (unsigned char)c >= 0x80;
}

static bool source_identifier_continue(char c) {
	return source_identifier_start(c) || (c >= '0' && c <= '9');
}

static void advance_source_position(long *position, int *line, int *column) {
	const char c = g_src[*position];
	++*position;
	if (c == '\n') {
		++*line;
		*column = 1;
	}
	else if (c == '\t') {
		*column += 8 - (*column - 1) % 8;
	}
	else {
		++*column;
	}
}

static bool source_number_start(long position) {
	const char c = g_src[position];
	if (c >= '0' && c <= '9') {
		return true;
	}
	return c == '.' && position + 1 < g_src_len && g_src[position + 1] >= '0' && g_src[position + 1] <= '9';
}

static void skip_number_source(long *position, int *line, int *column) {
	advance_source_position(position, line, column);
	while (*position < g_src_len) {
		const char c = g_src[*position];
		if (c == '+' || c == '-') {
			const char previous = g_src[*position - 1];
			if (previous != 'e' && previous != 'E' && previous != 'p' && previous != 'P') {
				return;
			}
		}
		else if (!source_identifier_continue(c) && c != '.' && c != '\'') {
			return;
		}
		advance_source_position(position, line, column);
	}
}

static void skip_quoted_source(long *position, int *line, int *column, char quote) {
	advance_source_position(position, line, column);
	while (*position < g_src_len) {
		const char c = g_src[*position];
		advance_source_position(position, line, column);
		if (c == '\\' && *position < g_src_len) {
			advance_source_position(position, line, column);
		}
		else if (c == quote) {
			break;
		}
	}
}

static int raw_string_prefix_length(long position) {
	if (position + 1 < g_src_len && g_src[position] == 'R' && g_src[position + 1] == '"') {
		return 2;
	}
	if (position + 3 < g_src_len && g_src[position] == 'u' && g_src[position + 1] == '8'
		&& g_src[position + 2] == 'R' && g_src[position + 3] == '"') {
		return 4;
	}
	if (position + 2 < g_src_len && (g_src[position] == 'u' || g_src[position] == 'U' || g_src[position] == 'L')
		&& g_src[position + 1] == 'R' && g_src[position + 2] == '"') {
		return 3;
	}
	return 0;
}

static bool skip_raw_string_source(long *position, int *line, int *column) {
	const int prefix_length = raw_string_prefix_length(*position);
	if (!prefix_length) {
		return false;
	}
	const long delimiter_start = *position + prefix_length;
	long opening = delimiter_start;
	while (opening < g_src_len && opening - delimiter_start <= 16 && g_src[opening] != '(' && g_src[opening] != '\n') {
		++opening;
	}
	if (opening >= g_src_len || g_src[opening] != '(' || opening - delimiter_start > 16) {
		return false;
	}
	const long delimiter_length = opening - delimiter_start;
	long closing = opening + 1;
	while (closing + delimiter_length + 1 < g_src_len) {
		if (g_src[closing] == ')' && g_src[closing + delimiter_length + 1] == '"'
			&& strncmp(g_src + closing + 1, g_src + delimiter_start, delimiter_length) == 0) {
			const long finish = closing + delimiter_length + 2;
			while (*position < finish) {
				advance_source_position(position, line, column);
			}
			return true;
		}
		++closing;
	}
	return false;
}

static void skip_preprocessor_source(long *position, int *line, int *column) {
	while (*position < g_src_len) {
		if (g_src[*position] == '\\' && *position + 1 < g_src_len && g_src[*position + 1] == '\n') {
			advance_source_position(position, line, column);
			advance_source_position(position, line, column);
			continue;
		}
		if (g_src[*position] == '\\' && *position + 2 < g_src_len
			&& g_src[*position + 1] == '\r' && g_src[*position + 2] == '\n') {
			advance_source_position(position, line, column);
			advance_source_position(position, line, column);
			advance_source_position(position, line, column);
			continue;
		}
		if (g_src[*position] == '\n') {
			return;
		}
		advance_source_position(position, line, column);
	}
}

static source_token_kind punctuation_kind(char c) {
	switch (c) {
		case '{': return source_token_kind::left_brace;
		case '}': return source_token_kind::right_brace;
		case ';': return source_token_kind::semicolon;
		case '(': return source_token_kind::left_paren;
		case ')': return source_token_kind::right_paren;
		case ',': return source_token_kind::comma;
		case '<': return source_token_kind::less;
		case '>': return source_token_kind::greater;
		default: return source_token_kind::other;
	}
}

static int source_byte_column(long position) {
	long line_start = position;
	while (line_start > 0 && g_src[line_start - 1] != '\n') {
		--line_start;
	}
	return (int)(position - line_start + 1);
}

static bool ensure_source_tokens() {
	if (g_source_tokens) {
		return true;
	}
	if (!ensure_source()) {
		return false;
	}
	g_source_tokens = new auto_vec<source_token, 256>();
	auto_vec<int, 64> braces;
	long position = 0;
	int line = 1;
	int column = 1;
	bool line_has_content = false;
	while (position < g_src_len) {
		const char c = g_src[position];
		if (c == ' ' || c == '\r' || c == '\t' || c == '\n') {
			if (c == '\n') {
				line_has_content = false;
			}
			advance_source_position(&position, &line, &column);
			continue;
		}
		if (!line_has_content && c == '#') {
			skip_preprocessor_source(&position, &line, &column);
			continue;
		}
		if (c == '/' && position + 1 < g_src_len && g_src[position + 1] == '/') {
			while (position < g_src_len && g_src[position] != '\n') {
				advance_source_position(&position, &line, &column);
			}
			continue;
		}
		if (c == '/' && position + 1 < g_src_len && g_src[position + 1] == '*') {
			advance_source_position(&position, &line, &column);
			advance_source_position(&position, &line, &column);
			while (position < g_src_len) {
				if (g_src[position] == '*' && position + 1 < g_src_len && g_src[position + 1] == '/') {
					advance_source_position(&position, &line, &column);
					advance_source_position(&position, &line, &column);
					break;
				}
				if (g_src[position] == '\n') {
					line_has_content = false;
				}
				advance_source_position(&position, &line, &column);
			}
			continue;
		}
		if (skip_raw_string_source(&position, &line, &column)) {
			line_has_content = true;
			continue;
		}
		if (c == '"' || c == '\'') {
			line_has_content = true;
			skip_quoted_source(&position, &line, &column, c);
			continue;
		}
		const long start = position;
		const int token_line = line;
		const int token_column = column;
		source_token_kind kind = source_token_kind::other;
		if (source_number_start(position)) {
			skip_number_source(&position, &line, &column);
		}
		else if (source_identifier_start(c)) {
			kind = source_token_kind::identifier;
			do {
				advance_source_position(&position, &line, &column);
			} while (position < g_src_len && source_identifier_continue(g_src[position]));
		}
		else if (c == ':' && position + 1 < g_src_len && g_src[position + 1] == ':') {
			kind = source_token_kind::scope;
			advance_source_position(&position, &line, &column);
			advance_source_position(&position, &line, &column);
		}
		else {
			kind = punctuation_kind(c);
			advance_source_position(&position, &line, &column);
		}
		line_has_content = true;
		const int token_index = (int)g_source_tokens->length();
		g_source_tokens->safe_push({
			.kind = kind,
			.start = start,
			.finish = position,
			.line = token_line,
			.column = token_column,
			.byte_column = source_byte_column(start)
		});
		if (kind == source_token_kind::left_brace) {
			braces.safe_push(token_index);
		}
		else if (kind == source_token_kind::right_brace && !braces.is_empty()) {
			const int opening = braces.pop();
			(*g_source_tokens)[opening].pair = token_index;
			(*g_source_tokens)[token_index].pair = opening;
		}
	}
	return true;
}

static bool source_line(int line, const char **out_ptr, int *out_len) {
	if (!ensure_source()) return false;
	if (!g_src_lines) {
		g_src_lines = new auto_vec<long>();
		g_src_lines->safe_push(0);
		for (long i = 0; i < g_src_len; ++i) {
			if (g_src[i] == '\n') g_src_lines->safe_push(i + 1);
		}
	}
	if (line <= 0 || line - 1 >= (int)g_src_lines->length()) return false;
	const long start = (*g_src_lines)[line - 1];
	const long stop = line < (int)g_src_lines->length() ? (*g_src_lines)[line] : g_src_len;
	const char *p = g_src + start;
	int n = (int)(stop - start);
	if (n > 0 && p[n - 1] == '\n') --n;
	if (n > 0 && p[n - 1] == '\r') --n;
	*out_ptr = p;
	*out_len = n;
	return true;
}

static bool locate_name(location_t loc, const char *name, int len, int *out_line, int *out_col) {
	expanded_location xl;
	if (!expand_main(loc, &xl)) {
		return false;
	}
	if (xl.line <= 0 || xl.column <= 0) {
		return false;
	}
	const char *line = nullptr;
	int n = 0;
	if (!source_line(xl.line, &line, &n)) {
		return false;
	}
	int col = xl.column - 1;
	if (col > n) {
		col = n;
	}
	int best = -1;
	int best_distance = n + 1;
	for (int i = 0; i + len <= n; ++i) {
		if (strncmp(line + i, name, len) != 0) {
			continue;
		}
		if (i > 0 && source_identifier_continue(line[i - 1])) {
			continue;
		}
		if (i + len < n && source_identifier_continue(line[i + len])) {
			continue;
		}
		const int distance = i > col ? i - col : col - i;
		if (distance < best_distance) {
			best = i;
			best_distance = distance;
		}
	}
	if (best < 0) {
		return false;
	}
	*out_line = xl.line;
	*out_col = best + 1;
	return true;
}

static bool source_word_is(const char *line, int start, int len, const char *word) {
	return len == (int)strlen(word) && strncmp(line + start, word, len) == 0;
}

static bool auto_keyword_column(tree decl, int *out_line, int *out_col) {
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) {
		return false;
	}
	expanded_location xl;
	if (!expand_main(DECL_SOURCE_LOCATION(decl), &xl) || xl.line <= 0 || xl.column <= 0) {
		return false;
	}
	const char *line = nullptr;
	int n = 0;
	if (!source_line(xl.line, &line, &n)) {
		return false;
	}
	int i = name_byte_column(xl.file, xl.line, xl.column, IDENTIFIER_POINTER(id), (int)IDENTIFIER_LENGTH(id)) - 1;
	if (i < 0 || i > n) {
		return false;
	}
	while (true) {
		while (i > 0 && (line[i - 1] == ' ' || line[i - 1] == '\t' || line[i - 1] == '&' || line[i - 1] == '*')) {
			--i;
		}
		int start = i;
		while (start > 0 && source_identifier_continue(line[start - 1])) {
			--start;
		}
		const int len = i - start;
		if (source_word_is(line, start, len, "auto")) {
			*out_line = xl.line;
			*out_col = start + 1;
			return true;
		}
		if (len == 0 || !(source_word_is(line, start, len, "const") || source_word_is(line, start, len, "volatile"))) {
			return false;
		}
		i = start;
	}
}

static tree named_type_decl(tree type) {
	while (type && (TYPE_PTR_P(type) || TYPE_REF_P(type) || TREE_CODE(type) == ARRAY_TYPE)) {
		type = TREE_TYPE(type);
	}
	if (!type || !TYPE_P(type)) {
		return NULL_TREE;
	}
	tree name = TYPE_NAME(TYPE_MAIN_VARIANT(type));
	if (!name || TREE_CODE(name) != TYPE_DECL || !source_spelled_name(DECL_NAME(name))) {
		return NULL_TREE;
	}
	return name;
}

static void emit_auto_ref(tree decl) {
	if (!decl || TREE_CODE(decl) != VAR_DECL || DECL_ARTIFICIAL(decl)) {
		return;
	}
	tree type = TREE_TYPE(decl);
	if (!type || !TYPE_P(type) || type_uses_auto(type)) {
		return;
	}
	int line = 0;
	int col = 0;
	if (!auto_keyword_column(decl, &line, &col)) {
		return;
	}
	tree target = named_type_decl(type);
	expanded_location dx = target ? expand_cached(DECL_SOURCE_LOCATION(target)) : expanded_location{};
	if (!dx.file || dx.line <= 0 || dx.column <= 0) {
		target = decl;
		dx = expand_cached(DECL_SOURCE_LOCATION(decl));
	}
	if (!dx.file || dx.line <= 0 || dx.column <= 0) {
		return;
	}
	tree target_id = DECL_NAME(target);
	const char *target_name = IDENTIFIER_POINTER(target_id);
	const int def_col = name_byte_column(dx.file, dx.line, dx.column, target_name, (int)IDENTIFIER_LENGTH(target_id));
	out_printf("GSEREF\t%s\t%d\t%d\t4\tauto\t%s\t%d\t%d\t", main_input_filename, line, col, dx.file, dx.line, def_col);
	print_qualified_prefix(target);
	out_str(target_name);
	out_str("\t\t");
	if (const char *s = type_as_string(type, TFF_SCOPE)) {
		out_str_sanitized(s);
	}
	out_char('\n');
}

static void emit_at_name(location_t loc, const char *kind, tree id) {
	if (g_index_only || !kind) {
		return;
	}
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) {
		return;
	}
	const int len = (int)IDENTIFIER_LENGTH(id);
	int line = 0;
	int col = 0;
	if (locate_name(loc, IDENTIFIER_POINTER(id), len, &line, &col)) {
		out_printf("GSETOK\t%d\t%d\t%d\t%s\n", line, col, len, kind);
	}
}

static void emit_member_ref(location_t loc, tree field) {
	if (!field || TREE_CODE(field) != FIELD_DECL) {
		return;
	}
	tree id = DECL_NAME(field);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) {
		return;
	}
	const int len = (int)IDENTIFIER_LENGTH(id);
	int line = 0;
	int col = 0;
	if (!locate_name(loc, IDENTIFIER_POINTER(id), len, &line, &col)) {
		return;
	}
	emit_ref_at(main_input_filename, line, col, field, len);
}

/* Inside a coroutine's actor function every parameter has been rewritten into a
   field of the generated frame, and those fields carry no source location.  The
   original parameter is still on the ramp function, so recover it by name;
   without this, every parameter use in a coroutine body resolves to nothing and
   colours as a member.  */
static tree coroutine_frame_source_decl(tree field) {
	if (!field || TREE_CODE(field) != FIELD_DECL || !g_function || !is_coroutine_actor(g_function)) {
		return NULL_TREE;
	}
	const expanded_location dx = expand_cached(DECL_SOURCE_LOCATION(field));
	if (dx.file && dx.line > 0 && dx.column > 0) {
		return NULL_TREE;
	}
	tree ramp = DECL_RAMP_FN(g_function);
	tree name = DECL_NAME(field);
	if (!ramp || !name) {
		return NULL_TREE;
	}
	for (tree parm = DECL_ARGUMENTS(ramp); parm; parm = DECL_CHAIN(parm)) {
		if (DECL_P(parm) && DECL_NAME(parm) == name) {
			return parm;
		}
	}
	return NULL_TREE;
}

static bool source_token_equals(int index, const char *text) {
	if (!g_source_tokens || index < 0 || index >= (int)g_source_tokens->length()) {
		return false;
	}
	const source_token& token = (*g_source_tokens)[index];
	const long length = token.finish - token.start;
	return length == (long)strlen(text) && strncmp(g_src + token.start, text, length) == 0;
}

static tree source_token_identifier(int index) {
	if (!g_source_tokens || index < 0 || index >= (int)g_source_tokens->length()) {
		return NULL_TREE;
	}
	source_token& token = (*g_source_tokens)[index];
	if (token.kind != source_token_kind::identifier || token.finish <= token.start) {
		return NULL_TREE;
	}
	if (!token.ident) {
		token.ident = get_identifier_with_length(g_src + token.start, token.finish - token.start);
	}
	return token.ident;
}

static bool declaration_visible_at_token(tree decl, const source_token& use) {
	if (!decl || !DECL_P(decl)) {
		return false;
	}
	const location_t decl_loc = DECL_SOURCE_LOCATION(decl);
	if (decl_loc == UNKNOWN_LOCATION) {
		return true;
	}
	const expanded_location value = expand_cached(decl_loc);
	if (!value.file || !same_file_as_main(value.file)) {
		return true;
	}
	if (value.line != use.line) {
		return value.line < use.line;
	}
	return value.column <= use.byte_column;
}

static tree local_binding_at(tree name_id, const source_token& use) {
	if (!g_local_decls) {
		return NULL_TREE;
	}
	for (unsigned index = g_local_decls->length(); index > 0; --index) {
		tree decl = (*g_local_decls)[index - 1];
		if (decl && DECL_P(decl) && DECL_NAME(decl) == name_id && declaration_visible_at_token(decl, use)) {
			return decl;
		}
	}
	return NULL_TREE;
}

/* Query a namespace's binding table without triggering lazy module CMI
   loads. lookup_qualified_name lazy-loads pending bindings for names that
   live in unimported CMIs, and that load path segfaults cc1plus for some
   entities (hit on `number`, `scale`, `offset`, `remove`, `find`, ...).
   Any name actually used in this TU is already loaded, so skipping lazy
   slots loses nothing the scanner should see.  */
static tree loaded_namespace_binding(tree ns, tree name_id) {
	if (!ns || TREE_CODE(ns) != NAMESPACE_DECL || !name_id || TREE_CODE(name_id) != IDENTIFIER_NODE) {
		return NULL_TREE;
	}
	tree found = NULL_TREE;
	if (hash_table<named_decl_hash> *table = DECL_NAMESPACE_BINDINGS(ns)) {
		if (tree bind = table->find_with_hash(name_id, IDENTIFIER_HASH_VALUE(name_id))) {
			if (TREE_CODE(bind) != BINDING_VECTOR) {
				return bind;
			}
			binding_cluster *clusters = BINDING_VECTOR_CLUSTER_BASE(bind);
			const unsigned count = BINDING_VECTOR_NUM_CLUSTERS(bind);
			for (unsigned i = 0; i < count; ++i) {
				for (unsigned j = 0; j < BINDING_VECTOR_SLOTS_PER_CLUSTER; ++j) {
					binding_slot &slot = clusters[i].slots[j];
					if (slot.is_lazy()) {
						continue;
					}
					tree value = slot;
					if (!value || value == error_mark_node) {
						continue;
					}
					if (MAYBE_STAT_TYPE(value)) {
						return value;
					}
					if (!found) {
						found = value;
					}
				}
			}
		}
	}
	if (found) {
		return found;
	}
	if (vec<tree, va_gc> *inlinees = DECL_NAMESPACE_INLINEES(ns)) {
		for (tree inlinee : *inlinees) {
			if (tree binding = loaded_namespace_binding(inlinee, name_id)) {
				return binding;
			}
		}
	}
	return NULL_TREE;
}

static tree namespace_binding_at(tree scope_ns, tree name_id, LOOK_want want = LOOK_want::TYPE_NAMESPACE) {
	(void)want;
	for (tree ns = scope_ns; ns && TREE_CODE(ns) == NAMESPACE_DECL; ) {
		if (tree binding = loaded_namespace_binding(ns, name_id)) {
			return binding;
		}
		if (ns == global_namespace) {
			break;
		}
		ns = CP_DECL_CONTEXT(ns);
	}
	return NULL_TREE;
}

static tree visible_binding_at(tree name_id, const source_token& use, LOOK_want want = LOOK_want::TYPE_NAMESPACE) {
	if (tree binding = local_binding_at(name_id, use)) {
		return binding;
	}
	if (tree binding = class_binding(name_id)) {
		return binding;
	}
	return namespace_binding_at(g_scope, name_id, want);
}

static tree preferred_type_binding(tree binding) {
	if (!binding || binding == error_mark_node) {
		return NULL_TREE;
	}
	if (tree type_binding = MAYBE_STAT_TYPE(binding)) {
		return type_binding;
	}
	return MAYBE_STAT_DECL(binding);
}

static tree type_decl_from_binding(tree binding);

static tree binding_scope_type(tree binding) {
	binding = preferred_type_binding(binding);
	if (!binding) {
		return NULL_TREE;
	}
	if (TYPE_P(binding)) {
		return binding;
	}
	if (tree td = type_decl_from_binding(binding); td && TREE_CODE(td) == TYPE_DECL) {
		return TREE_TYPE(td);
	}
	return NULL_TREE;
}

static tree resolve_scope_component(tree scope, tree name_id, LOOK_want want = LOOK_want::TYPE_NAMESPACE) {
	if (!scope || !name_id) {
		return NULL_TREE;
	}
	scope = preferred_type_binding(scope);
	if (!scope) {
		return NULL_TREE;
	}
	if (TREE_CODE(scope) == NAMESPACE_DECL) {
		return loaded_namespace_binding(scope, name_id);
	}
	if (tree type = binding_scope_type(scope); type) {
		if (CLASS_TYPE_P(type)) {
			tree binding = lookup_qualified_name(type, name_id, want, true);
			return binding == error_mark_node ? NULL_TREE : binding;
		}
		if (TREE_CODE(type) == ENUMERAL_TYPE) {
			for (tree v = TYPE_VALUES(type); v; v = TREE_CHAIN(v)) {
				if (TREE_PURPOSE(v) == name_id) {
					tree cst = TREE_VALUE(v);
					return (cst && TREE_CODE(cst) == CONST_DECL) ? cst : NULL_TREE;
				}
			}
			return NULL_TREE;
		}
	}
	return NULL_TREE;
}

static bool source_bindings_match(tree left, tree right) {
	if (left == right) {
		return true;
	}
	tree left_type = preferred_type_binding(left);
	tree right_type = preferred_type_binding(right);
	if (left_type == right_type || declarations_match(left_type, right_type)) {
		return true;
	}
	return overload_contains(left, right_type) || overload_contains(right, left_type);
}

static int parse_qualified_chain(int first, int limit, int *components, int capacity) {
	if (!g_source_tokens || first < 0 || first >= limit || capacity < 2) {
		return 0;
	}
	if ((*g_source_tokens)[first].kind != source_token_kind::identifier) {
		return 0;
	}
	if (first > 0 && (*g_source_tokens)[first - 1].kind == source_token_kind::scope) {
		return 0;
	}
	int count = 1;
	components[0] = first;
	int cursor = first + 1;
	while (cursor + 1 < limit && count < capacity && (*g_source_tokens)[cursor].kind == source_token_kind::scope) {
		++cursor;
		if (cursor < limit && source_token_equals(cursor, "template")) {
			++cursor;
		}
		if (cursor >= limit || (*g_source_tokens)[cursor].kind != source_token_kind::identifier) {
			break;
		}
		components[count++] = cursor;
		++cursor;
	}
	return count >= 2 ? count : 0;
}

static bool using_declaration_chain_p(int first) {
	for (int index = first - 1; index >= 0; --index) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::semicolon || kind == source_token_kind::left_brace || kind == source_token_kind::right_brace) {
			return false;
		}
		if (source_token_equals(index, "=")) {
			return false;
		}
		if (source_token_equals(index, "using")) {
			return true;
		}
	}
	return false;
}

static int source_token_at(location_t location, source_token_kind kind) {
	if (!ensure_source_tokens() || location == UNKNOWN_LOCATION) {
		return -1;
	}
	expanded_location value;
	if (!expand_main(location, &value)) {
		return -1;
	}
	int low = 0;
	int high = (int)g_source_tokens->length();
	while (low < high) {
		const int middle = low + (high - low) / 2;
		const source_token& token = (*g_source_tokens)[middle];
		if (token.line < value.line || (token.line == value.line && token.byte_column < value.column)) {
			low = middle + 1;
		}
		else {
			high = middle;
		}
	}
	for (int index = low; index < (int)g_source_tokens->length(); ++index) {
		const source_token& token = (*g_source_tokens)[index];
		if (token.line != value.line || token.byte_column != value.column) {
			break;
		}
		if (token.kind == kind) {
			return index;
		}
	}
	return -1;
}

static bool qualifier_already_emitted(int line, int column, int length) {
	if (!g_emitted_qualifiers) {
		g_emitted_qualifiers = new hash_set<uint64_t, false, token_span_hash>();
	}
	return g_emitted_qualifiers->add(token_span_key(line, column, length));
}

static void emit_source_qualifier(const source_token& first, const source_token& final_scope) {
	if (first.line != final_scope.line || final_scope.finish <= final_scope.start || !main_input_filename) {
		return;
	}
	const int length = final_scope.column + (int)(final_scope.finish - final_scope.start) - first.column;
	if (qualifier_already_emitted(first.line, first.column, length)) {
		return;
	}
	out_printf("GSEQUAL\t%s\t%d\t%d\t%d\n", main_input_filename, first.line, first.column, length);
}

static hash_set<uint64_t, false, token_span_hash> *g_emitted_type_refs = nullptr;

static bool type_ref_already_emitted(int line, int column, int length) {
	if (!g_emitted_type_refs) {
		g_emitted_type_refs = new hash_set<uint64_t, false, token_span_hash>();
	}
	return g_emitted_type_refs->add(token_span_key(line, column, length));
}

static tree type_decl_from_binding(tree binding) {
	binding = preferred_type_binding(binding);
	if (!binding) {
		return NULL_TREE;
	}
	if (TREE_CODE(binding) == OVERLOAD) {
		for (ovl_iterator it(binding); it; ++it) {
			tree candidate = strip_using_decl(*it);
			if (candidate && TREE_CODE(candidate) == TEMPLATE_DECL) {
				candidate = DECL_TEMPLATE_RESULT(candidate);
			}
			if (candidate && (TREE_CODE(candidate) == TYPE_DECL || TREE_CODE(candidate) == CONCEPT_DECL)) {
				return candidate;
			}
		}
		return NULL_TREE;
	}
	binding = strip_using_decl(binding);
	if (binding && TREE_CODE(binding) == TEMPLATE_DECL) {
		binding = DECL_TEMPLATE_RESULT(binding);
	}
	if (binding && (TREE_CODE(binding) == TYPE_DECL || TREE_CODE(binding) == CONCEPT_DECL)) {
		return binding;
	}
	return NULL_TREE;
}

static void emit_type_use_ref(const source_token &use, tree decl) {
	if (!decl || !DECL_P(decl) || !main_input_filename) {
		return;
	}
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) {
		return;
	}
	const char *name = IDENTIFIER_POINTER(id);
	if (name[0] == '.' || strchr(name, ' ')) {
		return;
	}
	note_decl_origin(decl);
	const int use_len = (int)(use.finish - use.start);
	if (use_len <= 0) {
		return;
	}
	if (type_ref_already_emitted(use.line, use.byte_column, use_len)) {
		return;
	}
	if (!g_index_only) {
		out_printf("GSETOK\t%d\t%d\t%d\ttype\n", use.line, use.byte_column, use_len);
	}
	if (name[0] == '_' || !main_file_under_root()) {
		return;
	}
	const expanded_location dx = expand_cached(DECL_SOURCE_LOCATION(decl));
	if (!dx.file || dx.line <= 0 || dx.column <= 0) {
		return;
	}
	const int def_col = name_byte_column(dx.file, dx.line, dx.column, name, (int)IDENTIFIER_LENGTH(id));
	out_printf("GSEREF\t%s\t%d\t%d\t%d\t%s\t%s\t%d\t%d\t", main_input_filename, use.line, use.byte_column, use_len, name, dx.file, dx.line, def_col);
	print_qualified_prefix(decl);
	out_str(name);
	out_char('\n');
}

static bool source_token_is_char(int index, char c) {
	if (!g_source_tokens || index < 0 || index >= (int)g_source_tokens->length()) {
		return false;
	}
	const source_token &token = (*g_source_tokens)[index];
	return token.finish - token.start == 1 && g_src[token.start] == c;
}

static bool trailing_return_arrow_at(int minus) {
	if (minus < 1) {
		return false;
	}
	if (source_token_equals(minus - 1, "const") || source_token_equals(minus - 1, "noexcept")
		|| source_token_equals(minus - 1, "override") || source_token_equals(minus - 1, "final")
		|| source_token_is_char(minus - 1, '&')
		|| (*g_source_tokens)[minus - 1].kind == source_token_kind::right_brace) {
		return true;
	}
	if ((*g_source_tokens)[minus - 1].kind != source_token_kind::right_paren) {
		return false;
	}
	int parentheses = 0;
	for (int index = minus - 1, guard = 0; index >= 0 && guard < 512; --index, ++guard) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::right_paren) {
			++parentheses;
			continue;
		}
		if (kind != source_token_kind::left_paren || --parentheses > 0) {
			continue;
		}
		if (source_token_is_char(index - 1, ']')) {
			return true;
		}
		return index > 1 && (*g_source_tokens)[index - 1].kind == source_token_kind::identifier
			&& (source_token_equals(index - 2, "auto") || source_token_equals(index - 2, "operator"));
	}
	return false;
}

static bool source_token_follows_member_access(int index) {
	if (index <= 0) {
		return false;
	}
	int previous = index - 1;
	if (source_token_equals(previous, "template")) {
		--previous;
	}
	if (previous < 0) {
		return false;
	}
	if (source_token_is_char(previous, '.')) {
		return true;
	}
	return (*g_source_tokens)[previous].kind == source_token_kind::greater
		&& previous > 0
		&& source_token_is_char(previous - 1, '-')
		&& (*g_source_tokens)[previous - 1].finish == (*g_source_tokens)[previous].start
		&& !trailing_return_arrow_at(previous - 1);
}

static int source_token_lower_bound(location_t location) {
	const expanded_location value = expand_cached(location);
	int low = 0;
	int high = (int)g_source_tokens->length();
	while (low < high) {
		const int middle = low + (high - low) / 2;
		const source_token &token = (*g_source_tokens)[middle];
		if (token.line < value.line || (token.line == value.line && token.byte_column < value.column)) {
			low = middle + 1;
		}
		else {
			high = middle;
		}
	}
	return low < (int)g_source_tokens->length() ? low : (int)g_source_tokens->length() - 1;
}

static tree first_loc_cb(tree *tp, int *, void *data) {
	tree t = *tp;
	if (!t) {
		return NULL_TREE;
	}
	if (EXPR_P(t)) {
		const location_t loc = EXPR_LOCATION(t);
		if (loc != UNKNOWN_LOCATION && in_main_file(loc)) {
			*(location_t *)data = loc;
			return t;
		}
	}
	return NULL_TREE;
}

static tree record_field_named(tree type, int index) {
	tree id = source_token_identifier(index);
	if (!id) {
		return NULL_TREE;
	}
	for (tree f = TYPE_FIELDS(type); f; f = DECL_CHAIN(f)) {
		if (TREE_CODE(f) == FIELD_DECL && DECL_NAME(f) == id) {
			return f;
		}
	}
	return NULL_TREE;
}

static bool designator_list_p(int open_index, tree type) {
	const source_token &open = (*g_source_tokens)[open_index];
	return open.pair > open_index + 2
		&& (*g_source_tokens)[open_index + 1].kind == source_token_kind::other
		&& source_token_is_char(open_index + 1, '.')
		&& (*g_source_tokens)[open_index + 2].kind == source_token_kind::identifier
		&& record_field_named(type, open_index + 2) != NULL_TREE;
}

static void scan_designators(int open_index, tree type) {
	if (g_index_only || !type || !RECORD_OR_UNION_TYPE_P(type)) {
		return;
	}
	if (open_index < 0 || open_index >= (int)g_source_tokens->length()) {
		return;
	}
	const source_token &open = (*g_source_tokens)[open_index];
	if (open.kind != source_token_kind::left_brace || open.pair <= open_index || open.pair - open_index > 8192) {
		return;
	}
	for (int index = open_index + 1; index < open.pair; ++index) {
		const source_token &token = (*g_source_tokens)[index];
		if (token.kind == source_token_kind::left_brace) {
			if (token.pair > index) {
				index = token.pair;
			}
			continue;
		}
		if (token.kind != source_token_kind::other || !source_token_is_char(index, '.')) {
			continue;
		}
		const source_token_kind prev = (*g_source_tokens)[index - 1].kind;
		if (prev != source_token_kind::left_brace && prev != source_token_kind::comma) {
			continue;
		}
		if (index + 1 >= open.pair) {
			break;
		}
		tree field = record_field_named(type, index + 1);
		if (!field) {
			continue;
		}
		const source_token &name = (*g_source_tokens)[index + 1];
		out_printf("GSETOK\t%d\t%d\t%d\tmember\n", name.line, name.byte_column, (int)(name.finish - name.start));
		emit_ref_at(main_input_filename, name.line, name.byte_column, field, (int)(name.finish - name.start));
		++index;
		if (index + 2 < open.pair && source_token_is_char(index + 1, '=') && (*g_source_tokens)[index + 2].kind == source_token_kind::left_brace) {
			tree field_type = TREE_TYPE(field);
			if (field_type && RECORD_OR_UNION_TYPE_P(field_type)) {
				scan_designators(index + 2, field_type);
			}
		}
	}
}

static void scan_decl_designators(tree decl, tree init) {
	if (g_index_only || !decl || !init || !ensure_source_tokens()) {
		return;
	}
	tree ctor = init;
	if (TREE_CODE(ctor) == TARGET_EXPR) {
		ctor = TARGET_EXPR_INITIAL(ctor);
	}
	if (!ctor || TREE_CODE(ctor) != CONSTRUCTOR || !TREE_TYPE(ctor) || !RECORD_OR_UNION_TYPE_P(TREE_TYPE(ctor))) {
		return;
	}
	const int anchor = source_token_at(DECL_SOURCE_LOCATION(decl), source_token_kind::identifier);
	if (anchor < 0) {
		return;
	}
	const int count = (int)g_source_tokens->length();
	for (int index = anchor + 1, guard = 0; index < count && guard < 64; ++index, ++guard) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::semicolon) {
			return;
		}
		if (kind == source_token_kind::left_brace) {
			scan_designators(index, TREE_TYPE(ctor));
			return;
		}
	}
}

static void scan_return_designators(tree decl, int open, int close) {
	if (g_index_only || !decl || TREE_CODE(decl) != FUNCTION_DECL) {
		return;
	}
	tree fntype = TREE_TYPE(decl);
	if (!fntype || (TREE_CODE(fntype) != FUNCTION_TYPE && TREE_CODE(fntype) != METHOD_TYPE)) {
		return;
	}
	tree returned = TREE_TYPE(fntype);
	if (!returned || !RECORD_OR_UNION_TYPE_P(returned)) {
		return;
	}
	for (int index = open + 1; index < close; ++index) {
		if (!source_token_equals(index, "return")) {
			continue;
		}
		int cursor = index + 1;
		while (cursor < close && ((*g_source_tokens)[cursor].kind == source_token_kind::identifier
			|| (*g_source_tokens)[cursor].kind == source_token_kind::scope)) {
			++cursor;
		}
		if (cursor < close && (*g_source_tokens)[cursor].kind == source_token_kind::left_brace) {
			scan_designators(cursor, returned);
		}
	}
}

static void emit_directive_names() {
	if (g_index_only || !ensure_source_tokens()) {
		return;
	}
	const int count = (int)g_source_tokens->length();
	for (int i = 0; i < count; ++i) {
		const source_token &token = (*g_source_tokens)[i];
		if (token.kind != source_token_kind::identifier) {
			continue;
		}
		int cursor = -1;
		if (source_token_equals(i, "namespace")) {
			cursor = i + 1;
		}
		else if (i == 0 || (*g_source_tokens)[i - 1].line != token.line) {
			int head = i;
			if (source_token_equals(head, "export")) {
				++head;
			}
			if (source_token_equals(head, "import") || source_token_equals(head, "module")) {
				cursor = head + 1;
			}
		}
		if (cursor < 0) {
			continue;
		}
		int guard = 0;
		for (; cursor < count && guard < 48; ++cursor, ++guard) {
			const source_token &part = (*g_source_tokens)[cursor];
			if (part.kind == source_token_kind::semicolon || part.kind == source_token_kind::left_brace
				|| part.kind == source_token_kind::right_brace || part.kind == source_token_kind::left_paren
				|| part.kind == source_token_kind::less) {
				break;
			}
			if (part.kind != source_token_kind::identifier) {
				continue;
			}
			if (source_token_equals(cursor, "inline") || source_token_equals(cursor, "private")) {
				continue;
			}
			out_printf("GSETOK\t%d\t%d\t%d\tname_space\n", part.line, part.byte_column, (int)(part.finish - part.start));
		}
		i = cursor;
	}
}

static void emit_attribute_names() {
	if (g_index_only || !ensure_source_tokens()) {
		return;
	}
	const int count = (int)g_source_tokens->length();
	for (int i = 0; i + 1 < count; ++i) {
		if (!source_token_is_char(i, '[') || !source_token_is_char(i + 1, '[')) {
			continue;
		}
		if ((*g_source_tokens)[i + 1].start != (*g_source_tokens)[i].finish) {
			continue;
		}
		if (i + 2 < count && source_token_is_char(i + 2, '=')) {
			continue;
		}
		int cursor = i + 2;
		for (int guard = 0; cursor + 1 < count && guard < 32; ++cursor, ++guard) {
			const source_token &part = (*g_source_tokens)[cursor];
			if (part.kind == source_token_kind::left_brace || part.kind == source_token_kind::semicolon) {
				break;
			}
			if (source_token_is_char(cursor, ']') && source_token_is_char(cursor + 1, ']')
				&& (*g_source_tokens)[cursor + 1].start == part.finish) {
				++cursor;
				break;
			}
			if (part.kind == source_token_kind::identifier) {
				out_printf("GSETOK\t%d\t%d\t%d\tattribute\n", part.line, part.byte_column, (int)(part.finish - part.start));
			}
		}
		i = cursor;
	}
}

static void emit_type_name_at(location_t loc, tree type) {
	for (int guard = 0; type && TYPE_P(type) && guard < 8; ++guard) {
		const enum tree_code code = TREE_CODE(type);
		if (code == POINTER_TYPE || code == REFERENCE_TYPE || code == ARRAY_TYPE) {
			type = TREE_TYPE(type);
			continue;
		}
		break;
	}
	if (!type || !TYPE_P(type)) {
		return;
	}
	tree name = NULL_TREE;
	if (TREE_CODE(type) == TYPENAME_TYPE) {
		name = TYPENAME_TYPE_FULLNAME(type);
		if (name && TREE_CODE(name) == TEMPLATE_ID_EXPR) {
			name = TREE_OPERAND(name, 0);
		}
	}
	else {
		name = TYPE_NAME(TYPE_MAIN_VARIANT(type));
	}
	if (name && DECL_P(name)) {
		name = DECL_NAME(name);
	}
	if (!name || TREE_CODE(name) != IDENTIFIER_NODE) {
		return;
	}
	emit_at_name(loc, "type", name);
}

static tree decl_for_highlight(tree binding) {
	if (!binding) {
		return NULL_TREE;
	}
	if (TREE_CODE(binding) == BASELINK) {
		binding = BASELINK_FUNCTIONS(binding);
	}
	if (binding && TREE_CODE(binding) == OVERLOAD) {
		binding = OVL_FIRST(binding);
	}
	if (binding) {
		binding = strip_using_decl(binding);
	}
	if (binding && TREE_CODE(binding) == TEMPLATE_DECL) {
		binding = DECL_TEMPLATE_RESULT(binding);
	}
	if (binding && TYPE_P(binding)) {
		binding = TYPE_NAME(binding);
	}
	return (binding && DECL_P(binding)) ? binding : NULL_TREE;
}

static const char *highlight_kind_of(tree decl) {
	switch (TREE_CODE(decl)) {
		case NAMESPACE_DECL: return "name_space";
		case TYPE_DECL: return "type";
		case CONCEPT_DECL: return "type";
		case CONST_DECL: return "enum_member";
		case FUNCTION_DECL: return "function";
		case FIELD_DECL: return "member";
		case PARM_DECL: return DECL_TEMPLATE_PARM_P(decl) ? "type" : "parameter";
		case VAR_DECL: {
			tree ctx = DECL_CONTEXT(decl);
			return (!ctx || TREE_CODE(ctx) == NAMESPACE_DECL || TREE_CODE(ctx) == TRANSLATION_UNIT_DECL) ? "global" : "variable";
		}
		default: return nullptr;
	}
}

static void emit_component_token(const source_token &use, tree binding) {
	tree decl = decl_for_highlight(binding);
	if (!decl) {
		return;
	}
	const char *kind = highlight_kind_of(decl);
	if (!kind) {
		return;
	}
	const int use_len = (int)(use.finish - use.start);
	if (use_len <= 0) {
		return;
	}
	if (type_ref_already_emitted(use.line, use.byte_column, use_len)) {
		return;
	}
	if (!g_index_only) {
		out_printf("GSETOK\t%d\t%d\t%d\t%s\n", use.line, use.byte_column, use_len, kind);
	}
	if (main_file_under_root()) {
		emit_ref_at(main_input_filename, use.line, use.byte_column, decl, use_len);
	}
}

static bool token_scope_declares(tree name_id, int limit) {
	if (!name_id || !g_source_tokens || limit <= 0) {
		return false;
	}
	const int floor = limit > 4096 ? limit - 4096 : 0;
	int depth = 0;
	int opening = -1;
	for (int i = limit - 1; i >= floor; --i) {
		const source_token_kind kind = (*g_source_tokens)[i].kind;
		if (kind == source_token_kind::right_brace) {
			++depth;
		}
		else if (kind == source_token_kind::left_brace) {
			if (depth == 0) {
				opening = i;
				break;
			}
			--depth;
		}
	}
	if (opening < 0) {
		return false;
	}
	int ranges[4];
	int range_count = 0;
	ranges[range_count++] = opening + 1;
	ranges[range_count++] = limit;
	if (opening > 0 && (*g_source_tokens)[opening - 1].kind == source_token_kind::right_paren) {
		int parens = 0;
		for (int i = opening - 1; i >= 0; --i) {
			const source_token_kind kind = (*g_source_tokens)[i].kind;
			if (kind == source_token_kind::right_paren) {
				++parens;
			}
			else if (kind == source_token_kind::left_paren && --parens == 0) {
				ranges[range_count++] = i + 1;
				ranges[range_count++] = opening - 1;
				break;
			}
		}
	}
	const int total = (int)g_source_tokens->length();
	for (int r = 0; r + 1 < range_count; r += 2) {
		for (int i = ranges[r]; i < ranges[r + 1] && i < total; ++i) {
			if (i <= 0 || i + 1 >= total) {
				continue;
			}
			if ((*g_source_tokens)[i].kind != source_token_kind::identifier
				|| source_token_identifier(i) != name_id) {
				continue;
			}
			const source_token_kind next = (*g_source_tokens)[i + 1].kind;
			if (next != source_token_kind::comma && next != source_token_kind::semicolon
				&& next != source_token_kind::right_paren && next != source_token_kind::left_paren
				&& !source_token_is_char(i + 1, '=')) {
				continue;
			}
			const source_token_kind prev = (*g_source_tokens)[i - 1].kind;
			const bool arrow = prev == source_token_kind::greater && i >= 2
				&& source_token_is_char(i - 2, '-')
				&& (*g_source_tokens)[i - 2].finish == (*g_source_tokens)[i - 1].start;
			if (arrow) {
				continue;
			}
			if (prev == source_token_kind::greater || source_token_is_char(i - 1, '&')
				|| source_token_is_char(i - 1, '*')
				|| (prev == source_token_kind::identifier && !source_token_equals(i - 1, "return")
					&& !source_token_equals(i - 1, "case") && !source_token_equals(i - 1, "co_return")
					&& !source_token_equals(i - 1, "co_yield") && !source_token_equals(i - 1, "throw")
					&& !source_token_equals(i - 1, "delete") && !source_token_equals(i - 1, "sizeof"))) {
				return true;
			}
		}
	}
	return false;
}

static void emit_redundant_prefix(const int *components, int count, tree *resolved, const source_token& use) {
	for (int remaining = count - 1; remaining > 0; --remaining) {
		bool namespace_prefix = true;
		for (int removed = 0; removed < remaining; ++removed) {
			tree binding = preferred_type_binding(resolved[removed]);
			if (!binding || TREE_CODE(binding) != NAMESPACE_DECL) {
				namespace_prefix = false;
				break;
			}
		}
		if (!namespace_prefix) {
			continue;
		}
		const LOOK_want want = remaining == count - 1 ? LOOK_want::NORMAL : LOOK_want::TYPE_NAMESPACE;
		tree shortened = visible_binding_at(source_token_identifier(components[remaining]), use, want);
		if (token_scope_declares(source_token_identifier(components[remaining]), components[remaining])) {
			continue;
		}
		if (source_bindings_match(shortened, resolved[remaining])) {
			int final_scope = components[remaining] - 1;
			while (final_scope > components[remaining - 1] && (*g_source_tokens)[final_scope].kind != source_token_kind::scope) {
				--final_scope;
			}
			if ((*g_source_tokens)[final_scope].kind == source_token_kind::scope) {
				emit_source_qualifier((*g_source_tokens)[components[0]], (*g_source_tokens)[final_scope]);
			}
			return;
		}
	}
}

static tree shadowed_type_binding(int index, tree binding) {
	if (!binding || type_decl_from_binding(binding)) {
		return binding;
	}
	if (tree preferred = preferred_type_binding(binding); preferred && TREE_CODE(preferred) == NAMESPACE_DECL) {
		return binding;
	}
	tree retry = namespace_binding_at(g_scope, source_token_identifier(index));
	if (!retry) {
		return binding;
	}
	if (type_decl_from_binding(retry)) {
		return retry;
	}
	if (tree preferred = preferred_type_binding(retry); preferred && TREE_CODE(preferred) == NAMESPACE_DECL) {
		return retry;
	}
	return binding;
}

static void emit_dependent_member(int index) {
	if (g_index_only) {
		return;
	}
	const source_token &token = (*g_source_tokens)[index];
	int k = index - 2;
	int depth = 0;
	for (int guard = 0; k >= 0 && guard < 160; --k, ++guard) {
		const source_token_kind kind = (*g_source_tokens)[k].kind;
		if (kind == source_token_kind::greater) {
			++depth;
		}
		else if (kind == source_token_kind::less && --depth == 0) {
			break;
		}
	}
	const char *kind = "member";
	if (k > 0) {
		if (source_token_identifier(k - 1) && source_token_identifier(k - 1) == source_token_identifier(index)) {
			kind = "type";
		}
		else {
			int head = k - 1;
			while (head > 0 && ((*g_source_tokens)[head].kind == source_token_kind::identifier || (*g_source_tokens)[head].kind == source_token_kind::scope)) {
				--head;
			}
			if (source_token_equals(head, "typename")) {
				kind = "type";
			}
		}
	}
	out_printf("GSETOK\t%d\t%d\t%d\t%s\n", token.line, token.byte_column, (int)(token.finish - token.start), kind);
}

static bool standard_integer_type_chain(const int *components, int count) {
	if (count != 2 || !source_token_equals(components[0], "std")) {
		return false;
	}
	static const char *names[] = {
		"size_t",
		"ptrdiff_t",
		"int8_t",
		"int16_t",
		"int32_t",
		"int64_t",
		"uint8_t",
		"uint16_t",
		"uint32_t",
		"uint64_t",
		"int_fast8_t",
		"int_fast16_t",
		"int_fast32_t",
		"int_fast64_t",
		"uint_fast8_t",
		"uint_fast16_t",
		"uint_fast32_t",
		"uint_fast64_t",
		"int_least8_t",
		"int_least16_t",
		"int_least32_t",
		"int_least64_t",
		"uint_least8_t",
		"uint_least16_t",
		"uint_least32_t",
		"uint_least64_t",
		"intmax_t",
		"uintmax_t",
		"intptr_t",
		"uintptr_t",
	};
	for (const char *name : names) {
		if (source_token_equals(components[1], name)) {
			return true;
		}
	}
	return false;
}

static void scan_qualified_type_chain(int first, int limit, int exclude_final = -1, bool trailing_return_head = false) {
	if (first == exclude_final || using_declaration_chain_p(first)
		|| (!trailing_return_head && source_token_follows_member_access(first))) {
		return;
	}
	int components[32];
	const int count = parse_qualified_chain(first, limit, components, 32);
	if (count < 2) {
		if (first > 0 && (*g_source_tokens)[first - 1].kind == source_token_kind::scope) {
			if (first > 1 && (*g_source_tokens)[first - 2].kind == source_token_kind::greater
				&& (*g_source_tokens)[first - 1].start == (*g_source_tokens)[first - 2].finish) {
				emit_dependent_member(first);
			}
			return;
		}
		const source_token &use = (*g_source_tokens)[first];
		tree binding = visible_binding_at(source_token_identifier(first), use);
		if (first + 1 < limit && (*g_source_tokens)[first + 1].kind == source_token_kind::identifier) {
			binding = shadowed_type_binding(first, binding);
		}
		if (tree td = type_decl_from_binding(binding)) {
			emit_type_use_ref(use, td);
		}
		else {
			emit_component_token(use, binding);
		}
		return;
	}
	tree resolved[32];
	const source_token& use = (*g_source_tokens)[components[0]];
	resolved[0] = shadowed_type_binding(components[0], visible_binding_at(source_token_identifier(components[0]), use));
	if (!resolved[0]) {
		return;
	}
	if (tree td = type_decl_from_binding(resolved[0])) {
		emit_type_use_ref((*g_source_tokens)[components[0]], td);
	}
	else {
		emit_component_token((*g_source_tokens)[components[0]], resolved[0]);
	}
	bool chain_ok = true;
	for (int index = 1; index < count; ++index) {
		const LOOK_want want = index == count - 1 ? LOOK_want::NORMAL : LOOK_want::TYPE_NAMESPACE;
		resolved[index] = resolve_scope_component(resolved[index - 1], source_token_identifier(components[index]), want);
		if (!resolved[index]) {
			if (tree td = type_decl_from_binding(resolved[index - 1]); td && TREE_CODE(td) == TYPE_DECL && TREE_TYPE(td)
				&& (TREE_CODE(TREE_TYPE(td)) == TEMPLATE_TYPE_PARM || TREE_CODE(TREE_TYPE(td)) == TYPENAME_TYPE)) {
				const source_token &part = (*g_source_tokens)[components[index]];
				const char *dependent_kind = components[0] > 0 && source_token_equals(components[0] - 1, "typename") ? "type" : "member";
				if (!g_index_only) {
					out_printf("GSETOK\t%d\t%d\t%d\t%s\n", part.line, part.byte_column, (int)(part.finish - part.start), dependent_kind);
				}
			}
			chain_ok = false;
			break;
		}
		if (tree td = type_decl_from_binding(resolved[index])) {
			emit_type_use_ref((*g_source_tokens)[components[index]], td);
		}
		else {
			emit_component_token((*g_source_tokens)[components[index]], resolved[index]);
		}
	}
	if (!chain_ok) {
		return;
	}
	tree final_binding = preferred_type_binding(resolved[count - 1]);
	if (!final_binding || TREE_CODE(final_binding) == NAMESPACE_DECL) {
		return;
	}
	if (g_index_only || components[count - 1] == exclude_final || standard_integer_type_chain(components, count)) {
		return;
	}
	emit_redundant_prefix(components, count, resolved, use);
}

static void scan_binding_type_qualifiers(int opening, int closing, bool skip_nested = true) {
	if (!g_source_tokens || opening < 0 || closing <= opening) {
		return;
	}
	for (int index = opening + 1; index < closing; ++index) {
		const source_token& token = (*g_source_tokens)[index];
		if (skip_nested && token.kind == source_token_kind::left_brace && token.binding_scope && token.pair > index) {
			index = token.pair;
			continue;
		}
		if (token.kind == source_token_kind::identifier) {
			scan_qualified_type_chain(index, closing);
		}
	}
}

static bool source_token_matches_identifier(int index, tree identifier) {
	if (!identifier || TREE_CODE(identifier) != IDENTIFIER_NODE || !g_source_tokens || index < 0 || index >= (int)g_source_tokens->length()) {
		return false;
	}
	const source_token& token = (*g_source_tokens)[index];
	return token.kind == source_token_kind::identifier
		&& token.finish - token.start == (long)IDENTIFIER_LENGTH(identifier)
		&& strncmp(g_src + token.start, IDENTIFIER_POINTER(identifier), token.finish - token.start) == 0;
}

static void scan_parameter_names(int anchor, int finish) {
	if (g_index_only) {
		return;
	}
	int index = anchor + 1;
	while (index < finish) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::left_paren) {
			break;
		}
		if (kind == source_token_kind::semicolon || kind == source_token_kind::left_brace) {
			return;
		}
		++index;
	}
	int depth = 0;
	for (; index + 1 < finish; ++index) {
		const source_token &token = (*g_source_tokens)[index];
		if (token.kind == source_token_kind::left_paren) {
			++depth;
			continue;
		}
		if (token.kind == source_token_kind::right_paren) {
			if (--depth == 0) {
				return;
			}
			continue;
		}
		if (depth != 1 || token.kind != source_token_kind::identifier) {
			continue;
		}
		const source_token &next = (*g_source_tokens)[index + 1];
		const bool ends = next.kind == source_token_kind::comma
			|| next.kind == source_token_kind::right_paren
			|| source_token_is_char(index + 1, '=');
		if (!ends) {
			continue;
		}
		const source_token &prev = (*g_source_tokens)[index - 1];
		if (prev.kind == source_token_kind::scope || source_token_is_char(index - 1, '.')) {
			continue;
		}
		out_printf("GSETOK\t%d\t%d\t%d\tparameter\n", token.line, token.byte_column, (int)(token.finish - token.start));
	}
}

static void emit_local_ref(const source_token &use, const source_token &declaration) {
	if (!main_input_filename || !main_file_under_root()) {
		return;
	}
	const int use_len = (int)(use.finish - use.start);
	if (use_len <= 0 || declaration.finish <= declaration.start) {
		return;
	}
	out_printf("GSEREF\t%s\t%d\t%d\t%d\t", main_input_filename, use.line, use.byte_column, use_len);
	for (long p = use.start; p < use.finish; ++p) {
		out_char(g_src[p]);
	}
	out_printf("\t%s\t%d\t%d\t", main_input_filename, declaration.line, declaration.byte_column);
	for (long p = declaration.start; p < declaration.finish; ++p) {
		out_char(g_src[p]);
	}
	out_char('\n');
}

static bool lambda_introducer_p(int index) {
	if (!source_token_is_char(index, '[')) {
		return false;
	}
	if (index == 0) {
		return true;
	}
	const source_token_kind previous = (*g_source_tokens)[index - 1].kind;
	return previous != source_token_kind::identifier && previous != source_token_kind::right_paren
		&& !source_token_is_char(index - 1, ']');
}

static int requires_expression_at(int brace) {
	if (brace < 1) {
		return -1;
	}
	if (source_token_equals(brace - 1, "requires")) {
		return brace - 1;
	}
	if ((*g_source_tokens)[brace - 1].kind != source_token_kind::right_paren) {
		return -1;
	}
	int parentheses = 0;
	for (int index = brace - 1, guard = 0; index >= 0 && guard < 256; --index, ++guard) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::right_paren) {
			++parentheses;
			continue;
		}
		if (kind == source_token_kind::left_paren && --parentheses == 0) {
			return source_token_equals(index - 1, "requires") ? index - 1 : -1;
		}
	}
	return -1;
}

static bool lambda_body_brace_p(int brace) {
	for (int index = brace - 1, guard = 0; index >= 0 && guard < 96; --index, ++guard) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::semicolon || kind == source_token_kind::left_brace
			|| kind == source_token_kind::right_brace) {
			return false;
		}
		if (!source_token_is_char(index, ']')) {
			continue;
		}
		int depth = 0;
		for (int back = index - 1, inner = 0; back >= 0 && inner < 96; --back, ++inner) {
			if (source_token_is_char(back, ']')) {
				++depth;
				continue;
			}
			if (!source_token_is_char(back, '[')) {
				continue;
			}
			if (depth > 0) {
				--depth;
				continue;
			}
			if (!lambda_introducer_p(back)) {
				return false;
			}
			const source_token_kind after = (*g_source_tokens)[index + 1].kind;
			return after == source_token_kind::left_paren || after == source_token_kind::less
				|| after == source_token_kind::left_brace;
		}
		return false;
	}
	return false;
}

static bool qualified_declarator_start_p(int index) {
	if (index == 0) {
		return true;
	}
	const source_token_kind previous = (*g_source_tokens)[index - 1].kind;
	if (previous == source_token_kind::semicolon || previous == source_token_kind::left_brace
		|| previous == source_token_kind::right_brace) {
		return true;
	}
	return source_token_equals(index - 1, "auto") || source_token_equals(index - 1, "export")
		|| source_token_equals(index - 1, "inline") || source_token_equals(index - 1, "static")
		|| source_token_equals(index - 1, "constexpr") || source_token_equals(index - 1, "consteval");
}

static int declarator_chain_limit(int index, int count) {
	for (int k = index, guard = 0; k < count && guard < 64; ++k, ++guard) {
		const source_token_kind kind = (*g_source_tokens)[k].kind;
		if (kind == source_token_kind::left_paren || kind == source_token_kind::semicolon
			|| kind == source_token_kind::left_brace) {
			return k;
		}
	}
	return count;
}

static void register_parameter_names(int open_paren, int limit, int *names, const char **kinds, int *count, int capacity) {
	int depth = 0;
	for (int index = open_paren, guard = 0; index < limit && guard < 256; ++index, ++guard) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::left_paren) {
			++depth;
			continue;
		}
		if (kind == source_token_kind::right_paren) {
			if (--depth == 0) {
				return;
			}
			continue;
		}
		if (depth != 1 || kind != source_token_kind::identifier || *count >= capacity) {
			continue;
		}
		const source_token_kind next = (*g_source_tokens)[index + 1].kind;
		if (next != source_token_kind::comma && next != source_token_kind::right_paren && !source_token_is_char(index + 1, '=')) {
			continue;
		}
		if ((*g_source_tokens)[index - 1].kind == source_token_kind::scope || source_token_is_char(index - 1, '.')) {
			continue;
		}
		kinds[*count] = "parameter";
		names[(*count)++] = index;
	}
}

static void register_lambda_names(int introducer, int limit, int *names, const char **kinds, int *count, int capacity) {
	int cursor = introducer + 1;
	int depth = 1;
	for (int guard = 0; cursor < limit && guard < 256; ++cursor, ++guard) {
		if (source_token_is_char(cursor, '[')) {
			++depth;
			continue;
		}
		if (source_token_is_char(cursor, ']')) {
			if (--depth == 0) {
				break;
			}
			continue;
		}
		if (depth != 1 || (*g_source_tokens)[cursor].kind != source_token_kind::identifier || *count >= capacity) {
			continue;
		}
		const bool starts_capture = source_token_is_char(cursor - 1, '[')
			|| (*g_source_tokens)[cursor - 1].kind == source_token_kind::comma
			|| source_token_is_char(cursor - 1, '&');
		if (starts_capture && source_token_is_char(cursor + 1, '=')) {
			kinds[*count] = "variable";
			names[(*count)++] = cursor;
		}
	}
	if (cursor >= limit) {
		return;
	}
	++cursor;
	if (cursor < limit && (*g_source_tokens)[cursor].kind == source_token_kind::less) {
		int angle = 0;
		for (int guard = 0; cursor < limit && guard < 64; ++cursor, ++guard) {
			const source_token_kind kind = (*g_source_tokens)[cursor].kind;
			if (kind == source_token_kind::less) {
				++angle;
			}
			else if (kind == source_token_kind::greater && --angle == 0) {
				++cursor;
				break;
			}
		}
	}
	if (cursor < limit && (*g_source_tokens)[cursor].kind == source_token_kind::left_paren) {
		register_parameter_names(cursor, limit, names, kinds, count, capacity);
	}
}

static void scan_template_body(int open, int close) {
	if (g_index_only) {
		return;
	}
	int lambda_parms[64];
	const char *lambda_kinds[64];
	int lambda_count = 0;
	int local_vars[48];
	int local_var_count = 0;
	for (int index = open + 1; index < close; ++index) {
		const source_token &token = (*g_source_tokens)[index];
		if (lambda_introducer_p(index)) {
			register_lambda_names(index, close, lambda_parms, lambda_kinds, &lambda_count, 64);
		}
		else if (source_token_equals(index, "requires") && (*g_source_tokens)[index + 1].kind == source_token_kind::left_paren) {
			register_parameter_names(index + 1, close, lambda_parms, lambda_kinds, &lambda_count, 64);
		}
		if (token.kind == source_token_kind::less && source_token_is_char(index - 1, ']')) {
			int angle = 0;
			for (int cursor = index, guard = 0; cursor < close && guard < 64; ++cursor, ++guard) {
				const source_token_kind kind = (*g_source_tokens)[cursor].kind;
				if (kind == source_token_kind::less) {
					++angle;
					continue;
				}
				if (kind == source_token_kind::greater && --angle == 0) {
					break;
				}
				if (angle == 1 && kind == source_token_kind::identifier && cursor + 1 < close && lambda_count < 64) {
					const source_token_kind next = (*g_source_tokens)[cursor + 1].kind;
					if (next == source_token_kind::comma || next == source_token_kind::greater || source_token_is_char(cursor + 1, '=')) {
						lambda_kinds[lambda_count] = "type";
						lambda_parms[lambda_count] = cursor;
						const source_token &parm = (*g_source_tokens)[cursor];
						out_printf("GSETOK\t%d\t%d\t%d\t%s\n", parm.line, parm.byte_column, (int)(parm.finish - parm.start), lambda_kinds[lambda_count]);
						++lambda_count;
					}
				}
			}
			continue;
		}
		if (token.kind != source_token_kind::identifier) {
			continue;
		}
		if (source_token_equals(index, "auto")) {
			int cursor = index + 1;
			while (cursor < close && (source_token_is_char(cursor, '&') || source_token_is_char(cursor, '*'))) {
				++cursor;
			}
			if (cursor < close && source_token_is_char(cursor, '[')) {
				for (++cursor; cursor < close && !source_token_is_char(cursor, ']'); ++cursor) {
					const source_token &bind = (*g_source_tokens)[cursor];
					if (bind.kind == source_token_kind::identifier) {
						out_printf("GSETOK\t%d\t%d\t%d\tvariable\n", bind.line, bind.byte_column, (int)(bind.finish - bind.start));
					}
				}
				index = cursor;
			}
			continue;
		}
		const source_token &prev = (*g_source_tokens)[index - 1];
		bool dot = prev.kind == source_token_kind::other && source_token_is_char(index - 1, '.');
		const bool preceded_by_arrow = prev.kind == source_token_kind::greater && index >= 2
			&& source_token_is_char(index - 2, '-')
			&& prev.start == (*g_source_tokens)[index - 2].finish;
		if (preceded_by_arrow && trailing_return_arrow_at(index - 2)) {
			scan_qualified_type_chain(index, close, -1, true);
			continue;
		}
		bool arrow = preceded_by_arrow;
		if (!dot && !arrow && index >= 2 && source_token_equals(index - 1, "template")) {
			dot = source_token_is_char(index - 2, '.');
			arrow = !dot && index >= 3 && (*g_source_tokens)[index - 2].kind == source_token_kind::greater && source_token_is_char(index - 3, '-');
		}
		if (dot || arrow) {
			if (source_token_equals(index, "template")) {
				continue;
			}
			const bool call = index + 1 < close
				&& ((*g_source_tokens)[index + 1].kind == source_token_kind::left_paren || (*g_source_tokens)[index + 1].kind == source_token_kind::less);
			out_printf("GSETOK\t%d\t%d\t%d\t%s\n", token.line, token.byte_column, (int)(token.finish - token.start), call ? "function" : "member");
			continue;
		}
		if (prev.kind == source_token_kind::scope) {
			if (index > 1 && (*g_source_tokens)[index - 2].kind == source_token_kind::greater
				&& prev.start == (*g_source_tokens)[index - 2].finish) {
				emit_dependent_member(index);
			}
			continue;
		}
		tree id = source_token_identifier(index);
		if (!id) {
			continue;
		}
		if (index + 1 < close && local_var_count < 48) {
			const source_token &next = (*g_source_tokens)[index + 1];
			const bool decl_end = source_token_is_char(index + 1, '=') || next.kind == source_token_kind::semicolon || source_token_is_char(index + 1, ':');
			const bool decl_prev = prev.kind == source_token_kind::identifier || prev.kind == source_token_kind::greater
				|| source_token_is_char(index - 1, '&') || source_token_is_char(index - 1, '*');
			const bool keyword_prev = source_token_equals(index - 1, "return") || source_token_equals(index - 1, "case")
				|| source_token_equals(index - 1, "co_return") || source_token_equals(index - 1, "co_yield")
				|| source_token_equals(index - 1, "throw") || source_token_equals(index - 1, "goto")
				|| source_token_equals(index - 1, "new") || source_token_equals(index - 1, "delete")
				|| source_token_equals(index - 1, "sizeof") || source_token_equals(index - 1, "using")
				|| source_token_equals(index - 1, "operator") || source_token_equals(index - 1, "else");
			if (decl_end && decl_prev && !keyword_prev) {
				local_vars[local_var_count++] = index;
				out_printf("GSETOK\t%d\t%d\t%d\tvariable\n", token.line, token.byte_column, (int)(token.finish - token.start));
				continue;
			}
		}
		bool lambda_parm = false;
		for (int p = 0; p < lambda_count; ++p) {
			if (source_token_identifier(lambda_parms[p]) == id) {
				out_printf("GSETOK\t%d\t%d\t%d\t%s\n", token.line, token.byte_column, (int)(token.finish - token.start), lambda_kinds[p]);
				emit_local_ref(token, (*g_source_tokens)[lambda_parms[p]]);
				lambda_parm = true;
				break;
			}
		}
		if (lambda_parm) {
			continue;
		}
		bool local_use = false;
		for (int p = 0; p < local_var_count; ++p) {
			if (source_token_identifier(local_vars[p]) == id) {
				out_printf("GSETOK\t%d\t%d\t%d\tvariable\n", token.line, token.byte_column, (int)(token.finish - token.start));
				local_use = true;
				break;
			}
		}
		if (local_use) {
			continue;
		}
		int components[32];
		if (parse_qualified_chain(index, close, components, 32) >= 2) {
			scan_qualified_type_chain(index, close);
			continue;
		}
		tree binding = local_binding_at(id, token);
		if (!binding) {
			binding = class_binding(id);
		}
		if (!binding) {
			continue;
		}
		if (tree td = type_decl_from_binding(binding)) {
			emit_type_use_ref(token, td);
		}
		else {
			emit_component_token(token, binding);
		}
	}
}

/* Match a class-head at INDEX and report its name token and the opening brace of
   its definition. Forward declarations, elaborated-type-specifiers, `enum class`
   and unnamed types report no head, so callers leave the enclosing scope alone.  */
static bool class_definition_head(int index, int count, int *name_out, int *open_out) {
	if (!source_token_equals(index, "class") && !source_token_equals(index, "struct")
		&& !source_token_equals(index, "union")) {
		return false;
	}
	if (index > 0 && source_token_equals(index - 1, "enum")) {
		return false;
	}
	int name = -1;
	int open = -1;
	bool bases = false;
	int cursor = index + 1;
	for (int guard = 0; cursor < count && guard < 96; ++cursor, ++guard) {
		const source_token &part = (*g_source_tokens)[cursor];
		if (part.kind == source_token_kind::semicolon) {
			break;
		}
		if (part.kind == source_token_kind::left_brace) {
			open = cursor;
			break;
		}
		if (source_token_is_char(cursor, '[')) {
			int brackets = 0;
			for (; cursor < count; ++cursor) {
				if (source_token_is_char(cursor, '[')) {
					++brackets;
				}
				else if (source_token_is_char(cursor, ']') && --brackets == 0) {
					break;
				}
			}
			continue;
		}
		if (source_token_is_char(cursor, ':')) {
			bases = true;
			continue;
		}
		if (!bases && part.kind == source_token_kind::identifier && !source_token_equals(cursor, "final")) {
			name = cursor;
		}
	}
	if (open < 0 || name < 0 || (*g_source_tokens)[open].pair <= open) {
		return false;
	}
	*name_out = name;
	*open_out = open;
	return true;
}

static void scan_template_prototypes() {
	if (g_index_only || !ensure_source_tokens()) {
		return;
	}
	const int count = (int)g_source_tokens->length();
	struct ns_frame { int close; tree ns; tree cls; };
	ns_frame stack[32];
	int depth = 0;
	for (int i = 0; i < count; ++i) {
		while (depth > 0 && i > stack[depth - 1].close) {
			--depth;
		}
		const source_token &token = (*g_source_tokens)[i];
		if (token.kind != source_token_kind::identifier) {
			continue;
		}
		tree scope = depth > 0 ? stack[depth - 1].ns : global_namespace;
		// A qualifier is only redundant when the shortened spelling still resolves to the same
		// entity, and inside a class body a member hides an enclosing-namespace name spelled the
		// same way. Without the class on this stack the scanner looks straight through to the
		// namespace and offers a fix that would rebind the name to the member.
		tree enclosing_class = depth > 0 ? stack[depth - 1].cls : NULL_TREE;
		if ((source_token_equals(i, "class") || source_token_equals(i, "struct")) && i + 2 < count
			&& (*g_source_tokens)[i + 1].kind == source_token_kind::identifier
			&& (*g_source_tokens)[i + 2].kind == source_token_kind::semicolon) {
			const source_token &fwd = (*g_source_tokens)[i + 1];
			out_printf("GSETOK\t%d\t%d\t%d\ttype\n", fwd.line, fwd.byte_column, (int)(fwd.finish - fwd.start));
			i += 2;
			continue;
		}
		if (source_token_equals(i, "namespace")) {
			int cursor = i + 1;
			tree ns = scope;
			for (int guard = 0; cursor < count && guard < 24; ++cursor, ++guard) {
				const source_token_kind kind = (*g_source_tokens)[cursor].kind;
				if (kind == source_token_kind::left_brace || kind == source_token_kind::semicolon) {
					break;
				}
				if (source_token_is_char(cursor, '=')) {
					ns = NULL_TREE;
					break;
				}
				if (kind == source_token_kind::identifier && ns) {
					tree next_ns = resolve_scope_component(ns, source_token_identifier(cursor), LOOK_want::NAMESPACE);
					next_ns = next_ns ? preferred_type_binding(next_ns) : NULL_TREE;
					ns = next_ns && TREE_CODE(next_ns) == NAMESPACE_DECL ? next_ns : NULL_TREE;
				}
			}
			if (cursor < count && (*g_source_tokens)[cursor].kind == source_token_kind::left_brace
				&& (*g_source_tokens)[cursor].pair > cursor && ns && depth < 32) {
				stack[depth++] = { (*g_source_tokens)[cursor].pair, ns, NULL_TREE };
				i = cursor;
			}
			continue;
		}
		if (int class_name = -1, class_open = -1; class_definition_head(i, count, &class_name, &class_open)) {
			tree cls = binding_scope_type(resolve_scope_component(
				enclosing_class ? enclosing_class : scope, source_token_identifier(class_name)));
			if (cls && CLASS_TYPE_P(cls) && depth < 32) {
				stack[depth++] = { (*g_source_tokens)[class_open].pair, scope, cls };
			}
			continue;
		}
		if (i + 1 < count && (*g_source_tokens)[i + 1].kind == source_token_kind::scope
			&& qualified_declarator_start_p(i)) {
			tree outer_scope = g_scope;
			tree outer_class = g_class_context;
			g_scope = scope;
			g_class_context = enclosing_class;
			scan_qualified_type_chain(i, declarator_chain_limit(i, count));
			g_class_context = outer_class;
			g_scope = outer_scope;
		}
		if (!source_token_equals(i, "template") || i + 1 >= count || (*g_source_tokens)[i + 1].kind != source_token_kind::less) {
			continue;
		}
		int cursor = i + 1;
		int angle = 0;
		int parm_names[16];
		const char *parm_kinds[16];
		int parm_count = 0;
		for (int guard = 0; cursor < count && guard < 96; ++cursor, ++guard) {
			const source_token_kind kind = (*g_source_tokens)[cursor].kind;
			if (kind == source_token_kind::less) {
				++angle;
				continue;
			}
			if (kind == source_token_kind::greater) {
				if (--angle == 0) {
					break;
				}
				continue;
			}
			if (kind == source_token_kind::semicolon || kind == source_token_kind::left_brace) {
				angle = -1;
				break;
			}
			if (angle == 1 && kind == source_token_kind::identifier && cursor + 1 < count && parm_count < 16) {
				const source_token_kind next = (*g_source_tokens)[cursor + 1].kind;
				if (next == source_token_kind::comma || next == source_token_kind::greater || source_token_is_char(cursor + 1, '=')) {
					parm_names[parm_count++] = cursor;
				}
			}
		}
		if (angle != 0 || cursor >= count) {
			continue;
		}
		const int header_close = cursor;
		int region_end = -1;
		int definition_open = -1;
		int parens = 0;
		for (int k = header_close + 1, guard = 0; k < count && guard < 220; ++k, ++guard) {
			const source_token_kind kind = (*g_source_tokens)[k].kind;
			if (kind == source_token_kind::left_paren) {
				++parens;
			}
			else if (kind == source_token_kind::right_paren && parens > 0) {
				--parens;
			}
			else if (kind == source_token_kind::left_brace) {
				if (requires_expression_at(k) >= 0 && (*g_source_tokens)[k].pair > k) {
					k = (*g_source_tokens)[k].pair;
					continue;
				}
				definition_open = k;
				break;
			}
			else if (kind == source_token_kind::semicolon && parens == 0) {
				region_end = k;
				break;
			}
		}
		for (int p = 0; p < parm_count; ++p) {
			const source_token &parm = (*g_source_tokens)[parm_names[p]];
			parm_kinds[p] = "type";
			out_printf("GSETOK\t%d\t%d\t%d\t%s\n", parm.line, parm.byte_column, (int)(parm.finish - parm.start), parm_kinds[p]);
		}
		if (region_end < 0) {
			if (definition_open > header_close) {
				tree outer_scope = g_scope;
				tree outer_class = g_class_context;
				g_scope = scope;
				g_class_context = enclosing_class;
				for (int k = header_close + 1; k < definition_open; ++k) {
					if ((*g_source_tokens)[k].kind == source_token_kind::identifier
						&& (*g_source_tokens)[k + 1].kind == source_token_kind::scope
						&& (*g_source_tokens)[k - 1].kind != source_token_kind::scope) {
						scan_qualified_type_chain(k, definition_open);
					}
				}
				g_class_context = outer_class;
				g_scope = outer_scope;
			}
			i = header_close;
			continue;
		}
		tree previous_scope = g_scope;
		tree previous_class = g_class_context;
		auto_vec<tree, 32> *previous_locals = g_local_decls;
		g_scope = scope;
		g_class_context = enclosing_class;
		g_local_decls = nullptr;
		for (int k = header_close + 1; k < region_end; ++k) {
			if ((*g_source_tokens)[k].kind != source_token_kind::left_brace || (*g_source_tokens)[k].pair <= k) {
				continue;
			}
			const int requires_index = requires_expression_at(k);
			if (requires_index >= 0) {
				scan_template_body(requires_index - 1, (*g_source_tokens)[k].pair);
				k = (*g_source_tokens)[k].pair;
			}
		}
		for (int k = i + 2; k < header_close; ++k) {
			if ((*g_source_tokens)[k].kind != source_token_kind::identifier) {
				continue;
			}
			bool is_parm_name = false;
			for (int p = 0; p < parm_count; ++p) {
				if (parm_names[p] == k) {
					is_parm_name = true;
					break;
				}
			}
			if (is_parm_name || (*g_source_tokens)[k - 1].kind == source_token_kind::scope) {
				continue;
			}
			scan_qualified_type_chain(k, header_close);
		}
		for (int k = header_close + 1; k < region_end; ++k) {
			const source_token &part = (*g_source_tokens)[k];
			if (part.kind != source_token_kind::identifier) {
				continue;
			}
			bool is_parm = false;
			for (int p = 0; p < parm_count; ++p) {
				if (source_token_identifier(parm_names[p]) == source_token_identifier(k)) {
					out_printf("GSETOK\t%d\t%d\t%d\t%s\n", part.line, part.byte_column, (int)(part.finish - part.start), parm_kinds[p]);
					is_parm = true;
					break;
				}
			}
			if (is_parm) {
				continue;
			}
			if (k > 0 && (*g_source_tokens)[k - 1].kind == source_token_kind::scope) {
				continue;
			}
			scan_qualified_type_chain(k, region_end);
		}
		scan_parameter_names(header_close, region_end);
		g_local_decls = previous_locals;
		g_class_context = previous_class;
		g_scope = previous_scope;
		i = region_end;
	}
}

static bool module_directive_at(int index) {
	const int cursor = source_token_equals(index, "export") ? index + 1 : index;
	return source_token_equals(cursor, "module") || source_token_equals(cursor, "import");
}

static void emit_identifier_inventory() {
	if (!g_audit || !main_file_under_root() || !ensure_source_tokens()) {
		return;
	}
	const int count = (int)g_source_tokens->length();
	const char *stack[64];
	int depth = 0;
	for (int i = 0; i < count; ++i) {
		const source_token &token = (*g_source_tokens)[i];
		const bool statement_start = i == 0
			|| (*g_source_tokens)[i - 1].kind == source_token_kind::semicolon
			|| (*g_source_tokens)[i - 1].kind == source_token_kind::left_brace
			|| (*g_source_tokens)[i - 1].kind == source_token_kind::right_brace;
		if (statement_start && module_directive_at(i)) {
			while (i + 1 < count && (*g_source_tokens)[i].kind != source_token_kind::semicolon) {
				++i;
			}
			continue;
		}
		if (token.kind == source_token_kind::left_brace) {
			if (depth < 64) {
				stack[depth] = requires_expression_at(i) >= 0 ? "requires_expression"
					: (lambda_body_brace_p(i) ? "lambda_body" : "block");
			}
			++depth;
			continue;
		}
		if (token.kind == source_token_kind::right_brace) {
			if (depth > 0) {
				--depth;
			}
			continue;
		}
		if (token.kind != source_token_kind::identifier) {
			continue;
		}
		tree id = source_token_identifier(i);
		if (!id || IDENTIFIER_KEYWORD_P(id)) {
			continue;
		}
		const char *context = depth > 0 && depth <= 64 ? stack[depth - 1] : "block";
		out_printf("GSEIDENT\t%d\t%d\t%d\t%s\n", token.line, token.byte_column, (int)(token.finish - token.start), context);
	}
}

static void emit_static_assert_names() {
	if (g_index_only || !ensure_source_tokens()) {
		return;
	}
	const int count = (int)g_source_tokens->length();
	struct scope_frame { int close; tree ns; tree cls; };
	scope_frame stack[32];
	int depth = 0;
	tree previous_scope = g_scope;
	tree previous_class = g_class_context;
	tree previous_function = g_function;
	auto_vec<tree, 32> *previous_locals = g_local_decls;
	g_local_decls = nullptr;
	g_function = NULL_TREE;
	for (int i = 0; i < count; ++i) {
		while (depth > 0 && i > stack[depth - 1].close) {
			--depth;
		}
		const source_token &token = (*g_source_tokens)[i];
		if (token.kind == source_token_kind::left_brace) {
			if (token.pair > i) {
				i = token.pair;
			}
			continue;
		}
		if (token.kind != source_token_kind::identifier) {
			continue;
		}
		tree scope = depth > 0 ? stack[depth - 1].ns : global_namespace;
		tree enclosing_class = depth > 0 ? stack[depth - 1].cls : NULL_TREE;
		if (source_token_equals(i, "namespace")) {
			int cursor = i + 1;
			tree ns = scope;
			for (int guard = 0; cursor < count && guard < 24; ++cursor, ++guard) {
				const source_token_kind kind = (*g_source_tokens)[cursor].kind;
				if (kind == source_token_kind::left_brace || kind == source_token_kind::semicolon) {
					break;
				}
				if (source_token_is_char(cursor, '=')) {
					ns = NULL_TREE;
					break;
				}
				if (kind == source_token_kind::identifier && ns) {
					tree next_ns = resolve_scope_component(ns, source_token_identifier(cursor), LOOK_want::NAMESPACE);
					next_ns = next_ns ? preferred_type_binding(next_ns) : NULL_TREE;
					ns = next_ns && TREE_CODE(next_ns) == NAMESPACE_DECL ? next_ns : NULL_TREE;
				}
			}
			if (cursor < count && (*g_source_tokens)[cursor].kind == source_token_kind::left_brace
				&& (*g_source_tokens)[cursor].pair > cursor && ns && depth < 32) {
				stack[depth++] = { (*g_source_tokens)[cursor].pair, ns, NULL_TREE };
				i = cursor;
			}
			continue;
		}
		if (int name = -1, open = -1; class_definition_head(i, count, &name, &open)) {
			tree cls = binding_scope_type(resolve_scope_component(
				enclosing_class ? enclosing_class : scope, source_token_identifier(name)));
			if (cls && CLASS_TYPE_P(cls) && depth < 32) {
				stack[depth++] = { (*g_source_tokens)[open].pair, scope, cls };
				i = open;
			}
			continue;
		}
		if (!source_token_equals(i, "static_assert") || i + 1 >= count
			|| (*g_source_tokens)[i + 1].kind != source_token_kind::left_paren) {
			continue;
		}
		int parentheses = 0;
		int close = -1;
		for (int cursor = i + 1; cursor < count; ++cursor) {
			const source_token_kind kind = (*g_source_tokens)[cursor].kind;
			if (kind == source_token_kind::left_paren) {
				++parentheses;
			}
			else if (kind == source_token_kind::right_paren && --parentheses == 0) {
				close = cursor;
				break;
			}
		}
		if (close < 0) {
			continue;
		}
		g_scope = scope;
		g_class_context = enclosing_class;
		scan_binding_type_qualifiers(i + 1, close, false);
		g_scope = previous_scope;
		g_class_context = previous_class;
		i = close;
	}
	g_local_decls = previous_locals;
	g_function = previous_function;
	g_class_context = previous_class;
	g_scope = previous_scope;
}

static int declaration_scan_start(tree decl, int anchor) {
	if (TREE_CODE(decl) == FUNCTION_DECL && !source_token_matches_identifier(anchor, DECL_NAME(decl))
		&& !DECL_CONSTRUCTOR_P(decl) && !DECL_DESTRUCTOR_P(decl) && !DECL_OVERLOADED_OPERATOR_P(decl)) {
		return anchor;
	}
	for (int index = anchor - 1; index >= 0; --index) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::semicolon || kind == source_token_kind::left_brace || kind == source_token_kind::right_brace) {
			return index + 1;
		}
	}
	return 0;
}

static int declaration_scan_finish(tree decl, int anchor) {
	int parentheses = 0;
	int braces = 0;
	for (int index = anchor; index < (int)g_source_tokens->length(); ++index) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::left_paren) {
			++parentheses;
		}
		else if (kind == source_token_kind::right_paren && parentheses > 0) {
			--parentheses;
		}
		else if (kind == source_token_kind::left_brace) {
			if (parentheses == 0 && braces == 0 && (TREE_CODE(decl) == FUNCTION_DECL || real_type_decl(decl))) {
				return index;
			}
			++braces;
		}
		else if (kind == source_token_kind::right_brace && braces > 0) {
			--braces;
		}
		else if (kind == source_token_kind::semicolon && parentheses == 0 && braces == 0) {
			return index;
		}
	}
	return (int)g_source_tokens->length();
}

static int trailing_return_arrow(int anchor, int finish) {
	int parentheses = 0;
	for (int index = anchor + 1; index < finish; ++index) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::left_paren) {
			++parentheses;
		}
		else if (kind == source_token_kind::right_paren && parentheses > 0) {
			--parentheses;
		}
		else if (parentheses == 0 && kind == source_token_kind::greater
			&& source_token_is_char(index - 1, '-')
			&& (*g_source_tokens)[index - 1].finish == (*g_source_tokens)[index].start) {
			return index;
		}
	}
	return -1;
}

static int find_decl_anchor(tree decl) {
	const location_t loc = DECL_SOURCE_LOCATION(decl);
	const int exact = source_token_at(loc, source_token_kind::identifier);
	if (exact >= 0 && source_token_matches_identifier(exact, DECL_NAME(decl))) {
		return exact;
	}
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || !ensure_source_tokens()) {
		return exact;
	}
	const expanded_location xl = expand_cached(loc);
	if (!xl.file || xl.line <= 0) {
		return exact;
	}
	int low = 0;
	int high = (int)g_source_tokens->length();
	while (low < high) {
		const int mid = low + (high - low) / 2;
		if ((*g_source_tokens)[mid].line < xl.line) low = mid + 1;
		else high = mid;
	}
	for (int i = low; i < (int)g_source_tokens->length() && (*g_source_tokens)[i].line == xl.line; ++i) {
		if ((*g_source_tokens)[i].kind == source_token_kind::identifier && source_token_matches_identifier(i, id)) {
			return i;
		}
	}
	return exact;
}

static void scan_preceding_annotations(int start) {
	if (!g_src || start <= 0 || start >= (int)g_source_tokens->length()) {
		return;
	}
	// declaration_scan_start halts just past the first `}`/`{`/`;` it meets walking back from
	// the declarator. A preceding `[[= ... {} ...]]` annotation carries a braced-init `{}`, so
	// when one is present the region is cut right after that `}` and `start - 1` is a
	// right_brace -- whether `start` then lands on the `]]` closer (last entry braced) or on a
	// `,` before a later unbraced entry. Either way, recover the whole block from its `[[`.
	if ((*g_source_tokens)[start - 1].kind != source_token_kind::right_brace) {
		return;
	}
	for (int k = start - 1, guard = 0; k >= 0 && guard < 160; --k, ++guard) {
		const source_token &tk = (*g_source_tokens)[k];
		if (tk.kind == source_token_kind::semicolon) {
			return;
		}
		if (tk.kind == source_token_kind::right_brace && tk.pair >= 0 && tk.pair < k) {
			k = tk.pair;
			continue;
		}
		for (long p = tk.start; p + 1 < g_src_len && p < tk.finish; ++p) {
			if (g_src[p] == '[' && g_src[p + 1] == '[') {
				scan_binding_type_qualifiers(k, start, false);
				return;
			}
		}
	}
}

static void scan_enumerator_annotations(tree cst) {
	if (g_index_only || !cst || TREE_CODE(cst) != CONST_DECL
		|| !in_main_file(DECL_SOURCE_LOCATION(cst)) || !ensure_source_tokens()) {
		return;
	}
	const int anchor = find_decl_anchor(cst);
	if (anchor < 0 || !source_token_is_char(anchor + 1, '[') || !source_token_is_char(anchor + 2, '[')) {
		return;
	}
	const int count = (int)g_source_tokens->length();
	int depth = 0;
	int close = -1;
	for (int index = anchor + 1; index < count; ++index) {
		if (source_token_is_char(index, '[')) {
			++depth;
		}
		else if (source_token_is_char(index, ']') && --depth == 0) {
			close = index;
			break;
		}
	}
	if (close < 0) {
		return;
	}
	tree previous_scope = g_scope;
	tree previous_class = g_class_context;
	tree previous_function = g_function;
	g_scope = enclosing_namespace(cst);
	g_class_context = TYPE_P(DECL_CONTEXT(cst)) ? DECL_CONTEXT(cst) : NULL_TREE;
	g_function = NULL_TREE;
	scan_binding_type_qualifiers(anchor + 1, close, false);
	g_function = previous_function;
	g_class_context = previous_class;
	g_scope = previous_scope;
}

static void push_template_parms(tree tmpl, auto_vec<tree, 32> *locals) {
	if (!tmpl || TREE_CODE(tmpl) != TEMPLATE_DECL) {
		return;
	}
	for (tree level = DECL_TEMPLATE_PARMS(tmpl); level; level = TREE_CHAIN(level)) {
		tree vec = TREE_VALUE(level);
		if (!vec || TREE_CODE(vec) != TREE_VEC) {
			continue;
		}
		for (int i = 0; i < TREE_VEC_LENGTH(vec); ++i) {
			tree e = TREE_VEC_ELT(vec, i);
			tree p = e ? TREE_VALUE(e) : NULL_TREE;
			if (p && DECL_P(p)) {
				locals->safe_push(p);
			}
		}
	}
}

static tree enclosing_template(tree decl) {
	const enum tree_code code = TREE_CODE(decl);
	if ((code == FUNCTION_DECL || code == VAR_DECL || code == TYPE_DECL) && DECL_LANG_SPECIFIC(decl) && DECL_TEMPLATE_INFO(decl)) {
		return DECL_TI_TEMPLATE(decl);
	}
	if (code == TYPE_DECL) {
		tree t = TREE_TYPE(decl);
		if (t && RECORD_OR_UNION_TYPE_P(t) && CLASSTYPE_TEMPLATE_INFO(t)) {
			return CLASSTYPE_TI_TEMPLATE(t);
		}
	}
	tree ctx = DECL_CONTEXT(decl);
	if (ctx && RECORD_OR_UNION_TYPE_P(ctx) && CLASSTYPE_TEMPLATE_INFO(ctx)) {
		tree primary = CLASSTYPE_TI_TEMPLATE(ctx);
		if (primary && TREE_CODE(primary) == TEMPLATE_DECL) {
			for (tree spec = DECL_TEMPLATE_SPECIALIZATIONS(primary); spec; spec = TREE_CHAIN(spec)) {
				tree spec_tmpl = TREE_VALUE(spec);
				if (spec_tmpl && TREE_CODE(spec_tmpl) == TEMPLATE_DECL) {
					tree result = DECL_TEMPLATE_RESULT(spec_tmpl);
					if (result && TREE_TYPE(result) == ctx) {
						return spec_tmpl;
					}
				}
			}
		}
		return primary;
	}
	return NULL_TREE;
}

static bool body_has_template_for(int open, int close) {
	for (int i = open + 1; i + 1 < close; ++i) {
		if ((*g_source_tokens)[i].kind == source_token_kind::identifier && source_token_equals(i, "template")
			&& (*g_source_tokens)[i + 1].kind == source_token_kind::identifier && source_token_equals(i + 1, "for")) {
			return true;
		}
	}
	return false;
}

static tree declared_function(tree decl) {
	if (!decl) return NULL_TREE;
	if (TREE_CODE(decl) == FUNCTION_DECL) return decl;
	if (TREE_CODE(decl) == TEMPLATE_DECL) {
		tree result = DECL_TEMPLATE_RESULT(decl);
		if (result && TREE_CODE(result) == FUNCTION_DECL) return result;
	}
	return NULL_TREE;
}

static bool declarator_id_matches(int end, int anchor, tree decl) {
	if (end == anchor) return true;
	if (end < 0) return false;
	tree fn = declared_function(decl);
	if (!fn) return false;
	if (DECL_OVERLOADED_OPERATOR_P(fn)) {
		return source_token_equals(end, "operator");
	}
	if (DECL_DESTRUCTOR_P(fn)) {
		return end > 0 && source_token_is_char(end - 1, '~');
	}
	if (DECL_CONSTRUCTOR_P(fn)) {
		tree ctx = DECL_CONTEXT(fn);
		tree owner = ctx && TYPE_P(ctx) ? TYPE_NAME(ctx) : NULL_TREE;
		return owner && DECL_P(owner) && source_token_matches_identifier(end, DECL_NAME(owner));
	}
	return false;
}

static bool parameter_list_of_declarator(int name, int paren) {
	if (paren <= name) return false;
	if (source_token_is_char(name, '~')) ++name;
	if (source_token_equals(name, "operator")) return true;
	if (paren == name + 1) return true;
	if ((*g_source_tokens)[name + 1].kind != source_token_kind::less) return false;
	int depth = 0;
	for (int index = name + 1; index < paren; ++index) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::less) ++depth;
		else if (kind == source_token_kind::greater) --depth;
	}
	return depth == 0 && (*g_source_tokens)[paren - 1].kind == source_token_kind::greater;
}

static int qualified_declarator_end(int start, int finish, int anchor, tree decl) {
	int angle = 0;
	int parens = 0;
	int end = -1;
	for (int index = start; index < finish; ++index) {
		const source_token_kind kind = (*g_source_tokens)[index].kind;
		if (kind == source_token_kind::less) {
			if (parens == 0) {
				++angle;
			}
		}
		else if (kind == source_token_kind::greater && parens == 0) {
			if (angle > 0) {
				--angle;
			}
			else if (source_token_is_char(index - 1, '-')
				&& (*g_source_tokens)[index - 1].finish == (*g_source_tokens)[index].start) {
				break;
			}
		}
		else if (kind == source_token_kind::left_paren) {
			if (parens == 0 && end >= 0 && parameter_list_of_declarator(end, index)) {
				break;
			}
			++parens;
		}
		else if (kind == source_token_kind::right_paren) {
			if (parens > 0) {
				--parens;
			}
		}
		else if (kind == source_token_kind::scope && angle == 0 && parens == 0) {
			end = index + 1;
		}
	}
	if (end >= 0 && end < finish && source_token_is_char(end, '~')) {
		++end;
	}
	if (!declarator_id_matches(end, anchor, decl)) {
		return -1;
	}
	if (end >= 0 && end + 1 < finish && (*g_source_tokens)[end].kind == source_token_kind::identifier
		&& !source_token_equals(end, "operator")
		&& (*g_source_tokens)[end + 1].kind == source_token_kind::less) {
		int targs = 0;
		int cursor = end + 1;
		for (; cursor < finish; ++cursor) {
			const source_token_kind kind = (*g_source_tokens)[cursor].kind;
			if (kind == source_token_kind::less) {
				++targs;
			}
			else if (kind == source_token_kind::greater && --targs <= 0) {
				break;
			}
		}
		end = cursor < finish ? cursor + 1 : finish;
	}
	return end > finish ? finish : end;
}

static void scan_declaration_type_qualifiers(tree decl, tree tmpl_override = NULL_TREE) {
	if (!decl || !DECL_P(decl) || (DECL_ARTIFICIAL(decl) && !real_type_decl(decl))
		|| ((TREE_CODE(decl) == VAR_DECL || TREE_CODE(decl) == FUNCTION_DECL) && DECL_LOCAL_DECL_P(decl))
		|| !in_main_file(DECL_SOURCE_LOCATION(decl)) || !ensure_source_tokens()) {
		return;
	}
	switch (TREE_CODE(decl)) {
		case FUNCTION_DECL:
		case VAR_DECL:
		case FIELD_DECL:
		case TYPE_DECL:
		case PARM_DECL:
		case CONCEPT_DECL:
		case TEMPLATE_DECL:
			break;
		default:
			return;
	}
	const int anchor = find_decl_anchor(decl);
	if (anchor < 0) {
		return;
	}
	const int start = declaration_scan_start(decl, anchor);
	const int finish = declaration_scan_finish(decl, anchor);
	const bool function_declarator = TREE_CODE(decl) == FUNCTION_DECL
		|| (TREE_CODE(decl) == TEMPLATE_DECL && DECL_TEMPLATE_RESULT(decl) && TREE_CODE(DECL_TEMPLATE_RESULT(decl)) == FUNCTION_DECL);
	const int trailing_return = function_declarator ? trailing_return_arrow(anchor, finish) : -1;
	tree previous_scope = g_scope;
	tree previous_function = g_function;
	tree previous_class = g_class_context;
	auto_vec<tree, 32> locals;
	auto_vec<tree, 32> *previous_locals = g_local_decls;
	tree declaration_scope = enclosing_namespace(decl);
	tree declaration_class = TYPE_P(DECL_CONTEXT(decl)) ? DECL_CONTEXT(decl) : NULL_TREE;
	tree declaration_function = TREE_CODE(decl) == FUNCTION_DECL ? decl : NULL_TREE;
	g_scope = declaration_scope;
	g_function = declaration_function;
	g_class_context = declaration_class;
	tree tmpl = tmpl_override ? tmpl_override : enclosing_template(decl);
	if (TREE_CODE(decl) == FUNCTION_DECL || tmpl) {
		g_local_decls = &locals;
		if (TREE_CODE(decl) == FUNCTION_DECL) {
			for (tree param = DECL_ARGUMENTS(decl); param; param = DECL_CHAIN(param)) {
				if (DECL_P(param)) {
					g_local_decls->safe_push(param);
				}
			}
		}
		push_template_parms(tmpl, &locals);
	}
	const int declarator_id = qualified_declarator_end(start, finish, anchor, decl);
	const bool qualified_declarator = declarator_id > start;
	if (qualified_declarator) {
		g_scope = lexical_namespace_of(decl);
		g_class_context = NULL_TREE;
		g_function = NULL_TREE;
	}
	scan_preceding_annotations(start);
	for (int index = start; index < finish; ++index) {
		if (qualified_declarator && index == declarator_id) {
			g_scope = declaration_scope;
			g_class_context = declaration_class;
			g_function = declaration_function;
		}
		if ((*g_source_tokens)[index].kind == source_token_kind::identifier) {
			scan_qualified_type_chain(index, finish, qualified_declarator ? declarator_id : anchor, trailing_return >= 0 && index == trailing_return + 1);
		}
	}
	g_scope = declaration_scope;
	g_class_context = declaration_class;
	g_function = declaration_function;
	if (TREE_CODE(decl) == FUNCTION_DECL && finish < (int)g_source_tokens->length()
		&& (*g_source_tokens)[finish].kind == source_token_kind::left_brace && (*g_source_tokens)[finish].pair > finish) {
		scan_return_designators(decl, finish, (*g_source_tokens)[finish].pair);
		if (tmpl || body_has_template_for(finish, (*g_source_tokens)[finish].pair)) {
			scan_template_body(finish, (*g_source_tokens)[finish].pair);
		}
	}
	if (TREE_CODE(decl) == FUNCTION_DECL
		|| (TREE_CODE(decl) == TEMPLATE_DECL && DECL_TEMPLATE_RESULT(decl) && TREE_CODE(DECL_TEMPLATE_RESULT(decl)) == FUNCTION_DECL)) {
		scan_parameter_names(anchor, finish);
	}
	g_local_decls = previous_locals;
	g_class_context = previous_class;
	g_function = previous_function;
	g_scope = previous_scope;
}

static void emit_qual(location_t use_loc, tree decl) {
	if (g_index_only) return;
	if (!g_scope || !decl || !DECL_P(decl) || use_loc == UNKNOWN_LOCATION) return;
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) return;
	const char *name = IDENTIFIER_POINTER(id);
	if (name[0] == '_' || name[0] == '.' || strchr(name, ' ')) return;
	const int located = source_token_at(get_start(use_loc), source_token_kind::identifier);
	if (located < 0) return;
	int head = located;
	while (head >= 2 && (*g_source_tokens)[head - 1].kind == source_token_kind::scope && (*g_source_tokens)[head - 2].kind == source_token_kind::identifier) {
		head -= 2;
	}
	if (using_declaration_chain_p(head)) return;
	int components[32];
	const int count = parse_qualified_chain(head, (int)g_source_tokens->length(), components, 32);
	if (count < 2) return;
	if (!source_token_matches_identifier(components[count - 1], id)) return;
	if (in_main_file(DECL_SOURCE_LOCATION(decl)) && find_decl_anchor(decl) == components[count - 1]) return;
	tree resolved[32];
	resolved[count - 1] = decl;
	tree ctx = CP_DECL_CONTEXT(decl);
	for (int index = count - 2; index >= 0; --index) {
		tree entity = NULL_TREE;
		for (int guard = 0; ctx && ctx != global_namespace && guard < 40; ++guard) {
			if (TREE_CODE(ctx) == NAMESPACE_DECL) {
				if (source_token_matches_identifier(components[index], DECL_NAME(ctx))) {
					entity = ctx;
					ctx = CP_DECL_CONTEXT(ctx);
					break;
				}
				if (!DECL_NAME(ctx) || DECL_NAMESPACE_INLINE_P(ctx)) {
					ctx = CP_DECL_CONTEXT(ctx);
					continue;
				}
				break;
			}
			if (TYPE_P(ctx)) {
				tree type_name = TYPE_NAME(ctx);
				if (type_name && DECL_P(type_name) && source_token_matches_identifier(components[index], DECL_NAME(type_name))) {
					entity = type_name;
					ctx = CP_DECL_CONTEXT(type_name);
				}
				break;
			}
			break;
		}
		if (!entity) return;
		resolved[index] = entity;
	}
	emit_redundant_prefix(components, count, resolved, (*g_source_tokens)[components[0]]);
}

struct emitted_targ_range {
	int line = 0;
	int column = 0;
	int end_line = 0;
	int end_column = 0;
};

static auto_vec<emitted_targ_range, 32> *g_emitted_targ_lists = nullptr;

static void emit_targ_range(const source_token& lt, const source_token& gt) {
	const int end_column = gt.column + (int)(gt.finish - gt.start);
	if (!g_emitted_targ_lists) {
		g_emitted_targ_lists = new auto_vec<emitted_targ_range, 32>();
	}
	for (const emitted_targ_range& r : *g_emitted_targ_lists) {
		if (r.line == lt.line && r.column == lt.column && r.end_line == gt.line && r.end_column == end_column) return;
	}
	g_emitted_targ_lists->safe_push({ .line = lt.line, .column = lt.column, .end_line = gt.line, .end_column = end_column });
	out_printf("GSETARG\t%s\t%d\t%d\t%d\t%d\n", main_input_filename, lt.line, lt.column, gt.line, end_column);
}

struct targ_list_span {
	int name = -1;
	int open = -1;
	int close = -1;
	bool brace_init = false;
	auto_vec<int, 8> commas;
};

static bool name_token_is(int index, tree name_id) {
	if (index < 0 || !name_id || TREE_CODE(name_id) != IDENTIFIER_NODE) return false;
	const source_token& name = (*g_source_tokens)[index];
	const long name_len = name.finish - name.start;
	return name.kind == source_token_kind::identifier && name_len == (long)IDENTIFIER_LENGTH(name_id) && strncmp(g_src + name.start, IDENTIFIER_POINTER(name_id), name_len) == 0;
}

static bool close_targ_list(targ_list_span *out) {
	const int limit = (int)g_source_tokens->length();
	const int open = out->open;
	if (open + 1 < limit && (*g_source_tokens)[open + 1].kind == source_token_kind::greater) return false;
	out->commas.truncate(0);
	out->close = -1;
	int angle = 1;
	int paren = 0;
	int brace = 0;
	for (int scan = open + 1; scan < limit && scan - open < 256; ++scan) {
		const source_token_kind kind = (*g_source_tokens)[scan].kind;
		if (kind == source_token_kind::left_paren) { ++paren; continue; }
		if (kind == source_token_kind::right_paren) { if (--paren < 0) return false; continue; }
		if (kind == source_token_kind::left_brace) { ++brace; continue; }
		if (kind == source_token_kind::right_brace) { if (--brace < 0) return false; continue; }
		if (paren > 0 || brace > 0) continue;
		if (kind == source_token_kind::semicolon) return false;
		if (kind == source_token_kind::less) ++angle;
		else if (kind == source_token_kind::comma && angle == 1) out->commas.safe_push(scan);
		else if (kind == source_token_kind::greater && --angle == 0) { out->close = scan; break; }
	}
	return out->close >= 0;
}

static bool targ_list_ending_at(int close, targ_list_span *out) {
	if (close < 1 || (*g_source_tokens)[close].kind != source_token_kind::greater) return false;
	int angle = 1;
	int nest = 0;
	int open = -1;
	for (int scan = close - 1; scan >= 0 && close - scan < 256; --scan) {
		const source_token_kind kind = (*g_source_tokens)[scan].kind;
		if (kind == source_token_kind::right_paren || kind == source_token_kind::right_brace) { ++nest; continue; }
		if (kind == source_token_kind::left_paren || kind == source_token_kind::left_brace) { if (--nest < 0) return false; continue; }
		if (nest > 0) continue;
		if (kind == source_token_kind::semicolon) return false;
		if (kind == source_token_kind::greater) ++angle;
		else if (kind == source_token_kind::less && --angle == 0) { open = scan; break; }
	}
	if (open < 1 || (*g_source_tokens)[open - 1].kind != source_token_kind::identifier) return false;
	out->name = open - 1;
	out->open = open;
	return close_targ_list(out) && out->close == close;
}

static bool find_explicit_targ_list(location_t use, bool allow_brace, targ_list_span *out) {
	if (!main_input_filename || use == UNKNOWN_LOCATION) return false;
	const location_t start = get_start(use);
	if (!in_main_file(start)) return false;
	const int first = source_token_at(start, source_token_kind::identifier);
	if (first < 0) return false;
	const int limit = (int)g_source_tokens->length();
	int cursor = first;
	while (cursor + 1 < limit && (*g_source_tokens)[cursor + 1].kind == source_token_kind::scope) {
		cursor += 2;
		if (cursor < limit && source_token_equals(cursor, "template")) ++cursor;
		if (cursor >= limit || (*g_source_tokens)[cursor].kind != source_token_kind::identifier) return false;
	}
	out->name = cursor;
	out->open = cursor + 1;
	if (out->open >= limit || (*g_source_tokens)[out->open].kind != source_token_kind::less) return false;
	if (!close_targ_list(out) || out->close + 1 >= limit) return false;
	const source_token_kind next = (*g_source_tokens)[out->close + 1].kind;
	if (next == source_token_kind::left_paren) out->brace_init = false;
	else if (allow_brace && next == source_token_kind::left_brace) out->brace_init = true;
	else return false;
	return true;
}

static tree deduction_source_arg(tree arg, bool *lossy) {
	for (int guard = 0; arg && guard < 16; ++guard) {
		if (location_wrapper_p(arg)) {
			arg = tree_strip_any_location_wrapper(arg);
			continue;
		}
		const enum tree_code code = TREE_CODE(arg);
		if (code == NOP_EXPR || code == CONVERT_EXPR || code == NON_LVALUE_EXPR) {
			tree inner = TREE_OPERAND(arg, 0);
			if (!inner || !TREE_TYPE(arg) || !TREE_TYPE(inner)
				|| !same_type_ignoring_top_level_qualifiers_p(non_reference(TREE_TYPE(arg)), non_reference(TREE_TYPE(inner)))) {
				*lossy = true;
				return arg;
			}
			arg = inner;
			continue;
		}
		if (code == TARGET_EXPR || code == AGGR_INIT_EXPR) {
			tree init = code == TARGET_EXPR ? TARGET_EXPR_INITIAL(arg) : arg;
			if (!init || TREE_CODE(init) != AGGR_INIT_EXPR || !AGGR_INIT_VIA_CTOR_P(init)) return arg;
			tree ctor = AGGR_INIT_EXPR_FN(init);
			if (ctor && TREE_CODE(ctor) == ADDR_EXPR) ctor = TREE_OPERAND(ctor, 0);
			if (!ctor || TREE_CODE(ctor) != FUNCTION_DECL || aggr_init_expr_nargs(init) < 2
				|| (!DECL_COPY_CONSTRUCTOR_P(ctor) && !DECL_MOVE_CONSTRUCTOR_P(ctor))) {
				*lossy = true;
				return arg;
			}
			arg = AGGR_INIT_EXPR_ARG(init, 1);
			continue;
		}
		return arg;
	}
	return arg;
}

struct element_span {
	int first = -1;
	int last = -1;
};

static int matching_paren(int open) {
	const int limit = (int)g_source_tokens->length();
	int depth = 0;
	for (int scan = open; scan < limit; ++scan) {
		const source_token& token = (*g_source_tokens)[scan];
		if (token.kind == source_token_kind::left_brace) {
			if (token.pair < 0) return -1;
			scan = token.pair;
			continue;
		}
		if (token.kind == source_token_kind::semicolon) return -1;
		if (token.kind == source_token_kind::left_paren) ++depth;
		else if (token.kind == source_token_kind::right_paren && --depth == 0) return scan;
	}
	return -1;
}

static int statement_end(int first) {
	const int limit = (int)g_source_tokens->length();
	int paren = 0;
	for (int scan = first; scan < limit; ++scan) {
		const source_token& token = (*g_source_tokens)[scan];
		if (token.kind == source_token_kind::left_brace) {
			if (token.pair < 0) return -1;
			scan = token.pair;
			continue;
		}
		if (token.kind == source_token_kind::right_brace) return -1;
		if (token.kind == source_token_kind::left_paren) ++paren;
		else if (token.kind == source_token_kind::right_paren && --paren < 0) return -1;
		else if (paren == 0 && token.kind == source_token_kind::semicolon) return scan;
	}
	return -1;
}

static bool split_source_elements(int first, int end, auto_vec<element_span, 8> *out) {
	out->truncate(0);
	int start = first;
	int paren = 0;
	for (int scan = first; scan < end; ++scan) {
		const source_token& token = (*g_source_tokens)[scan];
		if (token.kind == source_token_kind::left_brace) {
			if (token.pair < 0 || token.pair >= end) return false;
			scan = token.pair;
			continue;
		}
		if (token.kind == source_token_kind::right_brace) return false;
		if (token.kind == source_token_kind::left_paren) ++paren;
		else if (token.kind == source_token_kind::right_paren) { if (--paren < 0) return false; }
		else if (token.kind == source_token_kind::comma && paren == 0) {
			if (scan == start) return false;
			out->safe_push({ .first = start, .last = scan - 1 });
			start = scan + 1;
		}
	}
	if (paren != 0) return false;
	if (start < end) out->safe_push({ .first = start, .last = end - 1 });
	return true;
}

static tree literal_type(int index) {
	const source_token& token = (*g_source_tokens)[index];
	if (source_token_equals(index, "true") || source_token_equals(index, "false")) return boolean_type_node;
	const char *text = g_src + token.start;
	const long length = token.finish - token.start;
	if (length < 1 || !ISDIGIT(text[0])) return NULL_TREE;
	const bool hex = length > 1 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
	bool floating = false;
	for (long i = 0; i < length; ++i) {
		const char c = text[i];
		if (c == '.' || (!hex && (c == 'e' || c == 'E')) || (hex && (c == 'p' || c == 'P'))) floating = true;
	}
	const char last = text[length - 1];
	if (floating) {
		if (last == 'f' || last == 'F') return float_type_node;
		if (last == 'l' || last == 'L') return long_double_type_node;
		return ISDIGIT(last) || last == '.' ? double_type_node : NULL_TREE;
	}
	long digits = length;
	while (digits > 0 && strchr("uUlL", text[digits - 1])) --digits;
	char suffix[4] = {};
	const long suffix_length = length - digits;
	if (suffix_length > 3) return NULL_TREE;
	for (long i = 0; i < suffix_length; ++i) suffix[i] = (char)TOLOWER(text[digits + i]);
	if (suffix_length == 0) return !hex && text[0] != '0' && digits <= 9 ? integer_type_node : NULL_TREE;
	if (strcmp(suffix, "u") == 0) return unsigned_type_node;
	if (strcmp(suffix, "l") == 0) return long_integer_type_node;
	if (strcmp(suffix, "ul") == 0 || strcmp(suffix, "lu") == 0) return long_unsigned_type_node;
	if (strcmp(suffix, "ll") == 0) return long_long_integer_type_node;
	if (strcmp(suffix, "ull") == 0 || strcmp(suffix, "llu") == 0) return long_long_unsigned_type_node;
	return NULL_TREE;
}

static bool source_spells_value(const element_span& element, tree value) {
	if (element.first < 0 || element.last < element.first) return false;
	tree type = TYPE_MAIN_VARIANT(TREE_TYPE(value));
	if (element.first == element.last) {
		tree natural = literal_type(element.first);
		return natural && same_type_p(type, natural);
	}
	const source_token& closing = (*g_source_tokens)[element.last];
	int opening = -1;
	if (closing.kind == source_token_kind::right_brace) {
		opening = closing.pair;
	}
	else if (closing.kind == source_token_kind::right_paren) {
		for (int scan = element.first; scan < element.last && opening < 0; ++scan) {
			if ((*g_source_tokens)[scan].kind == source_token_kind::left_paren && matching_paren(scan) == element.last) opening = scan;
		}
	}
	if (opening <= element.first) return false;
	int name = opening - 1;
	targ_list_span spelled;
	if ((*g_source_tokens)[name].kind == source_token_kind::greater) {
		if (!targ_list_ending_at(name, &spelled)) return false;
		name = spelled.name;
	}
	if (name < element.first || !name_token_is(name, TYPE_IDENTIFIER(type))) return false;
	for (int scan = element.first; scan < name; ++scan) {
		const source_token& token = (*g_source_tokens)[scan];
		if (token.kind != source_token_kind::identifier && token.kind != source_token_kind::scope) return false;
	}
	return true;
}

static bool deduction_args(const auto_vec<tree, 8>& raw, const auto_vec<element_span, 8>& elements, auto_vec<tree, 8> *args) {
	if (raw.length() != elements.length()) return false;
	for (unsigned i = 0; i < raw.length(); ++i) {
		bool lossy = false;
		tree arg = deduction_source_arg(raw[i], &lossy);
		if (lossy || !arg || !TREE_TYPE(arg)) return false;
		if (!DECL_P(arg) && TREE_CONSTANT(arg) && !source_spells_value(elements[i], arg)) return false;
		args->safe_push(arg);
	}
	return true;
}

static bool template_args_deducible(tree fn, const auto_vec<tree, 8>& args, int kept) {
	tree tmpl = DECL_TI_TEMPLATE(fn);
	if (!tmpl || TREE_CODE(tmpl) != TEMPLATE_DECL) return false;
	tree explicit_targs = NULL_TREE;
	if (kept > 0) {
		tree written = INNERMOST_TEMPLATE_ARGS(DECL_TI_ARGS(fn));
		if (!written || TREE_VEC_LENGTH(written) < kept) return false;
		explicit_targs = make_tree_vec(kept);
		for (int i = 0; i < kept; ++i) TREE_VEC_ELT(explicit_targs, i) = TREE_VEC_ELT(written, i);
	}
	const unsigned nargs = args.length();
	tree *values = XALLOCAVEC(tree, nargs ? nargs : 1);
	for (unsigned i = 0; i < nargs; ++i) values[i] = args[i];
	tree targs = make_tree_vec(DECL_NTPARMS(tmpl));
	struct conversion **convs = XALLOCAVEC(struct conversion *, nargs ? nargs : 1);
	memset(convs, 0, sizeof(struct conversion *) * (size_t)(nargs ? nargs : 1));
	tree deduced = fn_type_unification(tmpl, explicit_targs, targs, values, nargs, NULL_TREE, DEDUCE_CALL, LOOKUP_NORMAL, convs, false, false);
	return deduced == fn;
}

static int trimmable_targ_count(tree fn, int written) {
	tree parms = INNERMOST_TEMPLATE_PARMS(DECL_TEMPLATE_PARMS(DECL_TI_TEMPLATE(fn)));
	if (!parms || TREE_VEC_LENGTH(parms) < written) return 0;
	for (int i = 0; i < written; ++i) {
		if (template_parameter_pack_p(TREE_VALUE(TREE_VEC_ELT(parms, i)))) return 0;
	}
	return written;
}

static void maybe_emit_deducible_template_args(tree call, tree fn, location_t use) {
	if (g_index_only) return;
	if (!DECL_LANG_SPECIFIC(fn) || !DECL_TEMPLATE_INFO(fn) || !DECL_USE_TEMPLATE(fn)) return;
	tree fntype = TREE_TYPE(fn);
	if (!fntype || TREE_CODE(fntype) != FUNCTION_TYPE) return;
	targ_list_span span;
	if (!find_explicit_targ_list(use, false, &span) || !name_token_is(span.name, DECL_NAME(fn))) return;
	const int end = matching_paren(span.close + 1);
	auto_vec<element_span, 8> elements;
	if (end < 0 || !split_source_elements(span.close + 2, end, &elements)) return;
	if ((int)elements.length() > call_expr_nargs(call)) return;
	auto_vec<tree, 8> raw;
	for (unsigned i = 0; i < elements.length(); ++i) raw.safe_push(CALL_EXPR_ARG(call, i));
	auto_vec<tree, 8> args;
	if (!deduction_args(raw, elements, &args)) return;
	if (template_args_deducible(fn, args, 0)) {
		emit_targ_range((*g_source_tokens)[span.open], (*g_source_tokens)[span.close]);
		return;
	}
	const int written = trimmable_targ_count(fn, (int)span.commas.length() + 1);
	for (int kept = 1; kept < written; ++kept) {
		if (template_args_deducible(fn, args, kept)) {
			emit_targ_range((*g_source_tokens)[span.commas[kept - 1]], (*g_source_tokens)[span.close - 1]);
			return;
		}
	}
}

enum class deduction_form {
	paren,
	direct_list,
	copy_list,
	copy
};

static tree spelled_class_template(tree type, int name) {
	if (!type || !TYPE_P(type)) return NULL_TREE;
	if (typedef_variant_p(type)) {
		if (tree info = TYPE_ALIAS_TEMPLATE_INFO(type)) {
			tree alias = TI_TEMPLATE(info);
			if (alias && TREE_CODE(alias) == TEMPLATE_DECL && PRIMARY_TEMPLATE_P(alias) && ctad_template_p(alias) && name_token_is(name, DECL_NAME(alias))) {
				return alias;
			}
		}
	}
	tree main = TYPE_MAIN_VARIANT(type);
	if (!CLASS_TYPE_P(main) || !TYPE_LANG_SPECIFIC(main) || !CLASSTYPE_TEMPLATE_INFO(main) || !CLASSTYPE_USE_TEMPLATE(main)) return NULL_TREE;
	tree tmpl = CLASSTYPE_TI_TEMPLATE(main);
	if (!tmpl || TREE_CODE(tmpl) != TEMPLATE_DECL || !ctad_template_p(tmpl) || !name_token_is(name, DECL_NAME(tmpl))) return NULL_TREE;
	return tmpl;
}

static bool is_class_template_specialization(tree type) {
	tree main = type && TYPE_P(type) ? TYPE_MAIN_VARIANT(type) : NULL_TREE;
	return main && CLASS_TYPE_P(main) && TYPE_LANG_SPECIFIC(main) && CLASSTYPE_TEMPLATE_INFO(main) && CLASSTYPE_USE_TEMPLATE(main);
}

static bool push_constructor_values(tree ctor, bool elided, auto_vec<tree, 8> *raw) {
	if (CONSTRUCTOR_IS_DESIGNATED_INIT(ctor)) return false;
	if (elided && CONSTRUCTOR_NELTS(ctor) == 1) {
		tree only = CONSTRUCTOR_ELT(ctor, 0)->value;
		if (only && TREE_CODE(only) == CONSTRUCTOR && TREE_TYPE(only) && TREE_CODE(TREE_TYPE(only)) == ARRAY_TYPE) ctor = only;
	}
	unsigned ix;
	tree index;
	tree value;
	FOR_EACH_CONSTRUCTOR_ELT(CONSTRUCTOR_ELTS(ctor), ix, index, value) {
		HOST_WIDE_INT repeat = 1;
		if (index && TREE_CODE(index) == RANGE_EXPR) {
			tree low = TREE_OPERAND(index, 0);
			tree high = TREE_OPERAND(index, 1);
			if (!tree_fits_shwi_p(low) || !tree_fits_shwi_p(high)) return false;
			repeat = tree_to_shwi(high) - tree_to_shwi(low) + 1;
			if (repeat < 1 || repeat > 4096) return false;
		}
		for (HOST_WIDE_INT i = 0; i < repeat; ++i) raw->safe_push(value);
	}
	return true;
}

static bool push_constructor_call_args(tree value, auto_vec<tree, 8> *raw) {
	if (TREE_CODE(value) == TARGET_EXPR) value = TARGET_EXPR_INITIAL(value);
	if (!value) return false;
	if (TREE_CODE(value) == AGGR_INIT_EXPR) {
		if (!AGGR_INIT_VIA_CTOR_P(value)) return false;
		for (int i = 1; i < aggr_init_expr_nargs(value); ++i) raw->safe_push(AGGR_INIT_EXPR_ARG(value, i));
		return true;
	}
	if (TREE_CODE(value) == CALL_EXPR) {
		tree fn = cp_get_callee_fndecl_nofold(value);
		if (!fn || !DECL_CONSTRUCTOR_P(fn)) return false;
		for (int i = 1; i < call_expr_nargs(value); ++i) raw->safe_push(CALL_EXPR_ARG(value, i));
		return true;
	}
	return false;
}

static bool class_targs_deducible(tree type, tree tmpl, tree init, int flags) {
	tree placeholder = make_template_placeholder(tmpl);
	if (!placeholder || placeholder == error_mark_node) return false;
	tree deduced = do_auto_deduction(placeholder, init, placeholder, tf_none, adc_variable_type, NULL_TREE, flags);
	return deduced && deduced != error_mark_node && TYPE_P(deduced) && same_type_ignoring_top_level_qualifiers_p(deduced, type);
}

static void emit_deducible_class_targs(tree type, const targ_list_span& span, tree value, deduction_form form, int list_start) {
	tree tmpl = spelled_class_template(type, span.name);
	if (!tmpl || !value || value == error_mark_node || list_start < 0) return;
	const bool list = form == deduction_form::direct_list || form == deduction_form::copy_list;
	int end = -1;
	int first = list_start + 1;
	if (list) end = (*g_source_tokens)[list_start].pair;
	else if (form == deduction_form::paren) end = matching_paren(list_start);
	else {
		first = list_start;
		end = statement_end(list_start);
	}
	auto_vec<element_span, 8> elements;
	if (end < first || !split_source_elements(first, end, &elements)) return;
	auto_vec<tree, 8> raw;
	if (form == deduction_form::copy) {
		raw.safe_push(value);
	}
	else if (TREE_CODE(value) == CONSTRUCTOR) {
		const bool braced_single = elements.length() == 1 && (*g_source_tokens)[elements[0].first].kind == source_token_kind::left_brace && (*g_source_tokens)[elements[0].first].pair == elements[0].last;
		if (!push_constructor_values(value, !braced_single, &raw)) return;
	}
	else if (!push_constructor_call_args(value, &raw)) {
		return;
	}
	auto_vec<tree, 8> args;
	if (!deduction_args(raw, elements, &args)) return;
	tree init = NULL_TREE;
	if (list) {
		vec<constructor_elt, va_gc> *elts = NULL;
		for (unsigned i = 0; i < args.length(); ++i) {
			CONSTRUCTOR_APPEND_ELT(elts, NULL_TREE, args[i]);
		}
		init = build_constructor(init_list_type_node, elts);
		CONSTRUCTOR_IS_DIRECT_INIT(init) = form == deduction_form::direct_list;
	}
	else if (form == deduction_form::paren) {
		if (args.is_empty()) return;
		for (unsigned i = args.length(); i > 0; --i) {
			init = tree_cons(NULL_TREE, args[i - 1], init);
		}
	}
	else {
		if (args.length() != 1) return;
		init = args[0];
	}
	const int flags = form == deduction_form::copy || form == deduction_form::copy_list ? LOOKUP_IMPLICIT : LOOKUP_NORMAL;
	if (!class_targs_deducible(type, tmpl, init, flags)) return;
	emit_targ_range((*g_source_tokens)[span.open], (*g_source_tokens)[span.close]);
}

static location_t first_main_location(tree node) {
	location_t found = UNKNOWN_LOCATION;
	tree probe = node;
	walk_tree_without_duplicates(&probe, first_loc_cb, &found);
	return found;
}

static bool find_braced_targ_list(tree ctor, tree type, targ_list_span *out) {
	const location_t inner = first_main_location(ctor);
	if (inner == UNKNOWN_LOCATION) {
		if (g_use_anchor == UNKNOWN_LOCATION || !in_main_file(g_use_anchor)) return false;
		const int limit = (int)g_source_tokens->length();
		int found = 0;
		targ_list_span candidate;
		for (int index = source_token_lower_bound(g_use_anchor), guard = 0; index < limit && guard < 64; ++index, ++guard) {
			const source_token& token = (*g_source_tokens)[index];
			if (token.kind == source_token_kind::semicolon) break;
			if (token.kind != source_token_kind::left_brace || index < 1) continue;
			if (targ_list_ending_at(index - 1, &candidate) && spelled_class_template(type, candidate.name)) {
				if (++found > 1) return false;
				out->name = candidate.name;
				out->open = candidate.open;
				out->close = candidate.close;
			}
		}
		return found == 1;
	}
	const int at = source_token_lower_bound(inner);
	int last_at = at;
	if (const unsigned count = CONSTRUCTOR_NELTS(ctor)) {
		const location_t last = first_main_location(CONSTRUCTOR_ELT(ctor, count - 1)->value);
		if (last != UNKNOWN_LOCATION) last_at = source_token_lower_bound(last);
	}
	for (int index = at, guard = 0; index >= 0 && guard < 256; --index, ++guard) {
		const source_token& token = (*g_source_tokens)[index];
		if (token.kind == source_token_kind::semicolon) return false;
		if (token.kind != source_token_kind::left_brace || token.pair <= at || token.pair <= last_at) continue;
		if (index < 1 || (*g_source_tokens)[index - 1].kind != source_token_kind::greater) return false;
		if (targ_list_ending_at(index - 1, out) && spelled_class_template(type, out->name)) return true;
	}
	return false;
}

static void maybe_emit_deducible_class_targs(tree t) {
	if (g_index_only || !ensure_source_tokens()) return;
	tree type = TREE_TYPE(t);
	if (!type || (!is_class_template_specialization(type) && !typedef_variant_p(type))) return;
	targ_list_span span;
	if (TREE_CODE(t) == AGGR_INIT_EXPR) {
		location_t use = EXPR_LOCATION(t);
		if (use == UNKNOWN_LOCATION) use = g_use_anchor;
		if (!find_explicit_targ_list(use, true, &span)) return;
		emit_deducible_class_targs(type, span, t, span.brace_init ? deduction_form::direct_list : deduction_form::paren, span.close + 1);
		return;
	}
	if (TREE_CODE(t) == CONSTRUCTOR && find_braced_targ_list(t, type, &span)) {
		emit_deducible_class_targs(type, span, t, deduction_form::direct_list, span.close + 1);
	}
}

static void maybe_emit_deducible_decl_targs(tree decl, tree value) {
	if (g_index_only || !decl || !VAR_P(decl) || DECL_ARTIFICIAL(decl) || !value || value == error_mark_node) return;
	tree type = TREE_TYPE(decl);
	if (!type || !CLASS_TYPE_P(type) || processing_template_decl || uses_template_parms(type) || !ensure_source_tokens()) return;
	const location_t location = DECL_SOURCE_LOCATION(decl);
	if (!main_input_filename || location == UNKNOWN_LOCATION || !in_main_file(location)) return;
	const int declarator = source_token_at(location, source_token_kind::identifier);
	const int limit = (int)g_source_tokens->length();
	if (declarator < 1 || declarator + 1 >= limit) return;
	int close = declarator - 1;
	while (close > 0 && (source_token_equals(close, "const") || source_token_equals(close, "volatile"))) --close;
	targ_list_span span;
	if (!targ_list_ending_at(close, &span)) return;
	const int after = declarator + 1;
	const source_token_kind next = (*g_source_tokens)[after].kind;
	if (next == source_token_kind::left_brace) {
		emit_deducible_class_targs(type, span, value, deduction_form::direct_list, after);
	}
	else if (next == source_token_kind::left_paren) {
		emit_deducible_class_targs(type, span, value, deduction_form::paren, after);
	}
	else if (source_token_equals(after, "=") && after + 1 < limit) {
		const bool braced = (*g_source_tokens)[after + 1].kind == source_token_kind::left_brace;
		emit_deducible_class_targs(type, span, value, braced ? deduction_form::copy_list : deduction_form::copy, after + 1);
	}
}

static void maybe_emit_deducible_initialized_targs(tree t) {
	if (TREE_CODE(t) == INIT_EXPR) {
		maybe_emit_deducible_decl_targs(TREE_OPERAND(t, 0), TREE_OPERAND(t, 1));
		return;
	}
	if (TREE_CODE(t) != CALL_EXPR || call_expr_nargs(t) < 1) return;
	tree fn = cp_get_callee_fndecl_nofold(t);
	if (!fn || !DECL_CONSTRUCTOR_P(fn)) return;
	tree object = tree_strip_nop_conversions(CALL_EXPR_ARG(t, 0));
	if (object && TREE_CODE(object) == ADDR_EXPR) maybe_emit_deducible_decl_targs(TREE_OPERAND(object, 0), t);
}

static tree callee_identifier(tree fn) {
	for (int guard = 0; fn && guard < 8; ++guard) {
		switch (TREE_CODE(fn)) {
			case TEMPLATE_ID_EXPR: fn = TREE_OPERAND(fn, 0); continue;
			case OVERLOAD: fn = OVL_FIRST(fn); continue;
			case BASELINK: fn = BASELINK_FUNCTIONS(fn); continue;
			case OBJ_TYPE_REF: {
				tree ref_class = obj_type_ref_class(fn);
				tree binfo = ref_class && RECORD_OR_UNION_TYPE_P(ref_class) ? TYPE_BINFO(ref_class) : NULL_TREE;
				tree vfn = binfo ? lookup_vfn_in_binfo(OBJ_TYPE_REF_TOKEN(fn), binfo) : NULL_TREE;
				if (!vfn) return NULL_TREE;
				fn = vfn;
				continue;
			}
			case FUNCTION_DECL:
			case TEMPLATE_DECL: return DECL_NAME(fn);
			case IDENTIFIER_NODE: return fn;
			default: return NULL_TREE;
		}
	}
	return NULL_TREE;
}

static const char *template_id_kind(tree fn) {
	for (int guard = 0; fn && guard < 8; ++guard) {
		switch (TREE_CODE(fn)) {
			case TEMPLATE_ID_EXPR: fn = TREE_OPERAND(fn, 0); continue;
			case OVERLOAD: fn = OVL_FIRST(fn); continue;
			case BASELINK: fn = BASELINK_FUNCTIONS(fn); continue;
			case TEMPLATE_DECL: fn = DECL_TEMPLATE_RESULT(fn); continue;
			case FUNCTION_DECL: return "function";
			case CONCEPT_DECL: return "type";
			case VAR_DECL: {
				tree ctx = DECL_CONTEXT(fn);
				return (!ctx || TREE_CODE(ctx) == NAMESPACE_DECL || TREE_CODE(ctx) == TRANSLATION_UNIT_DECL) ? "global" : "variable";
			}
			case TYPE_DECL: return "type";
			default: return nullptr;
		}
	}
	return nullptr;
}

static tree callee_decl(tree fn) {
	for (int guard = 0; fn && guard < 8; ++guard) {
		switch (TREE_CODE(fn)) {
			case TEMPLATE_ID_EXPR: fn = TREE_OPERAND(fn, 0); continue;
			case OVERLOAD: fn = OVL_FIRST(fn); continue;
			case BASELINK: fn = BASELINK_FUNCTIONS(fn); continue;
			case TEMPLATE_DECL: fn = DECL_TEMPLATE_RESULT(fn); continue;
			case FUNCTION_DECL: return fn;
			default: return NULL_TREE;
		}
	}
	return NULL_TREE;
}

static void print_ns_qualified(tree ns) {
	const char *stack[32];
	int n = 0;
	for (tree c = ns; c && TREE_CODE(c) == NAMESPACE_DECL && c != global_namespace && n < 32; c = DECL_CONTEXT(c)) {
		tree id = DECL_NAME(c);
		if (id && TREE_CODE(id) == IDENTIFIER_NODE) {
			const char *s = IDENTIFIER_POINTER(id);
			if (!(IDENTIFIER_LENGTH(id) >= 2 && s[0] == '_' && s[1] == '_'))
				stack[n++] = s;
		}
	}
	for (int i = n - 1; i >= 0; --i) {
		out_str(stack[i]);
		if (i) out_str("::");
	}
}

static tree template_id_decl(tree fn) {
	for (int guard = 0; fn && guard < 8; ++guard) {
		switch (TREE_CODE(fn)) {
			case TEMPLATE_ID_EXPR: fn = TREE_OPERAND(fn, 0); continue;
			case OVERLOAD: fn = OVL_FIRST(fn); continue;
			case BASELINK: fn = BASELINK_FUNCTIONS(fn); continue;
			case TEMPLATE_DECL: fn = DECL_TEMPLATE_RESULT(fn); continue;
			case FUNCTION_DECL:
			case VAR_DECL:
			case TYPE_DECL:
			case CONCEPT_DECL: return fn;
			default: return NULL_TREE;
		}
	}
	return NULL_TREE;
}

struct unused_local {
	int line = 0;
	int column = 0;
	int length = 0;
	const char *name = nullptr;
};

static auto_vec<unused_local> *g_unused_locals = nullptr;
static hash_set<uint64_t, false, token_span_hash> *g_unused_seen = nullptr;

static bool unused_local_shape(tree decl) {
	if (!decl || TREE_CODE(decl) != VAR_DECL || DECL_ARTIFICIAL(decl)) return false;
	if (TREE_STATIC(decl) || DECL_EXTERNAL(decl)) return false;
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) == 0) return false;
	return IDENTIFIER_POINTER(id)[0] != '_';
}

static bool name_mentioned_in_scope(int anchor, int scope_end, tree id) {
	for (int i = anchor + 1; i < scope_end; ++i) {
		if ((*g_source_tokens)[i].kind != source_token_kind::identifier) continue;
		if (source_token_identifier(i) == id) return true;
	}
	return false;
}

static void note_local_decl(tree decl, int scope_end) {
	if (g_index_only || !decl || TREE_CODE(decl) != VAR_DECL || !in_main_file(DECL_SOURCE_LOCATION(decl))) return;
	if (!main_file_under_root() || !ensure_source_tokens()) return;
	const bool placeholder = name_independent_decl_p(decl);
	if (!placeholder && !unused_local_shape(decl)) return;
	tree id = DECL_NAME(decl);
	const int anchor = find_decl_anchor(decl);
	if (anchor < 0 || !source_token_matches_identifier(anchor, id)) return;
	if (placeholder) {
		(*g_source_tokens)[anchor].placeholder_decl = true;
		return;
	}
	if (scope_end <= anchor || scope_end > (int)g_source_tokens->length()) return;
	if (name_mentioned_in_scope(anchor, scope_end, id)) return;
	const source_token &token = (*g_source_tokens)[anchor];
	const int length = (int)(token.finish - token.start);
	if (!g_unused_locals) {
		g_unused_locals = new auto_vec<unused_local>();
		g_unused_seen = new hash_set<uint64_t, false, token_span_hash>();
	}
	if (g_unused_seen->add(token_span_key(token.line, token.column, length))) return;
	g_unused_locals->safe_push({
		.line = token.line,
		.column = token.column,
		.length = length,
		.name = IDENTIFIER_POINTER(id)
	});
}

static bool placeholder_is_read() {
	for (unsigned i = 0; i < g_source_tokens->length(); ++i) {
		const source_token &token = (*g_source_tokens)[i];
		if (token.kind != source_token_kind::identifier || token.placeholder_decl) continue;
		if (token.finish - token.start == 1 && g_src[token.start] == '_') return true;
	}
	return false;
}

static void emit_unused_locals() {
	if (!g_unused_locals || !main_input_filename || placeholder_is_read()) return;
	for (const unused_local &entry : *g_unused_locals) {
		out_printf("GSEUNUSED\t%s\t%d\t%d\t%d\t%s\n", main_input_filename, entry.line, entry.column, entry.length, entry.name);
	}
}

struct module_import {
	int line = 0;
	char name[module_name_capacity] = {};
	bool exported = false;
};

static auto_vec<module_import> *g_module_imports = nullptr;
static char g_current_module[module_name_capacity] = {};
static bool g_module_scan_done = false;
static bool g_current_module_exported = false;

static bool token_text_is(const source_token &token, const char *text) {
	const long length = token.finish - token.start;
	if (length <= 0 || (size_t)length != strlen(text)) return false;
	return strncmp(g_src + token.start, text, (size_t)length) == 0;
}

static bool token_starts_line(const source_token &token) {
	for (long i = token.start - 1; i >= 0; --i) {
		const char c = g_src[i];
		if (c == '\n') return true;
		if (c != ' ' && c != '\t' && c != '\r') return false;
	}
	return true;
}

static void copy_module_span(long start, long finish, char *out) {
	size_t length = 0;
	for (long i = start; i < finish && length + 1 < module_name_capacity; ++i) {
		const char c = g_src[i];
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
		out[length++] = c;
	}
	out[length] = '\0';
}

static void copy_module_name(const char *from, char *out) {
	size_t length = 0;
	while (from[length] && length + 1 < module_name_capacity) {
		out[length] = from[length];
		++length;
	}
	out[length] = '\0';
}

static void primary_of(const char *name, char *out) {
	size_t length = 0;
	while (name[length] && name[length] != ':' && length + 1 < module_name_capacity) {
		out[length] = name[length];
		++length;
	}
	out[length] = '\0';
}

static void resolve_import(const char *spelling, char *out) {
	if (spelling[0] != ':') {
		copy_module_name(spelling, out);
		return;
	}
	primary_of(g_current_module, out);
	size_t length = strlen(out);
	for (size_t i = 0; spelling[i] && length + 1 < module_name_capacity; ++i) {
		out[length++] = spelling[i];
	}
	out[length] = '\0';
}

static hash_map<tree, auto_vec<tree> *> *g_reexports = nullptr;
static hash_map<tree, auto_vec<tree> *> *g_plain_imports = nullptr;
static hash_set<tree> *g_known_units = nullptr;
static bool g_reexport_scan_done = false;

static void add_unit_edge(hash_map<tree, auto_vec<tree> *> *graph, tree from, tree to) {
	bool existed = false;
	auto_vec<tree> *&edges = graph->get_or_insert(from, &existed);
	if (!existed) edges = new auto_vec<tree>();
	for (tree e : *edges) {
		if (e == to) return;
	}
	edges->safe_push(to);
}

static bool is_own_unit(const char *name, const char *own) {
	const size_t length = strlen(own);
	if (strncmp(name, own, length) != 0) return false;
	return name[length] == '\0' || name[length] == ':';
}

static bool line_prefix(const char *line, const char *end, const char *prefix, const char **rest) {
	const size_t length = strlen(prefix);
	if ((size_t)(end - line) < length || strncmp(line, prefix, length) != 0) return false;
	*rest = line + length;
	return true;
}

static void copy_directive_name(const char *from, const char *end, char *out) {
	size_t length = 0;
	for (const char *p = from; p < end && *p != ';' && length + 1 < module_name_capacity; ++p) {
		if (*p == ' ' || *p == '\t' || *p == '\r') continue;
		out[length++] = *p;
	}
	out[length] = '\0';
}

static bool resolve_unit_spelling(const char *name, const char *current, char *full) {
	if (!name[0] || !current[0] || name[0] == '<' || name[0] == '"') return false;
	if (name[0] != ':') {
		copy_module_name(name, full);
		return true;
	}
	primary_of(current, full);
	size_t length = strlen(full);
	for (size_t i = 0; name[i] && length + 1 < module_name_capacity; ++i) full[length++] = name[i];
	full[length] = '\0';
	return true;
}

static void scan_unit_reexports(const char *path) {
	FILE *f = fopen(path, "rb");
	if (!f) return;
	char buffer[16384];
	const size_t read = fread(buffer, 1, sizeof(buffer) - 1, f);
	fclose(f);
	buffer[read] = '\0';
	char current[module_name_capacity] = {};
	const char *line = buffer;
	while (*line) {
		const char *end = strchr(line, '\n');
		if (!end) end = line + strlen(line);
		while (line < end && (*line == ' ' || *line == '\t' || *line == '\r')) ++line;
		const char *rest = nullptr;
		char name[module_name_capacity];
		if (line == end || *line == '#') {
		}
		else if (line_prefix(line, end, "export module ", &rest) || line_prefix(line, end, "module ", &rest)) {
			copy_directive_name(rest, end, name);
			if (name[0] && !current[0]) {
				copy_module_name(name, current);
				g_known_units->add(get_identifier(current));
				g_unit_of_file->put(path_key(path), get_identifier(current));
			}
		}
		else if (line_prefix(line, end, "export import ", &rest)) {
			copy_directive_name(rest, end, name);
			char full[module_name_capacity];
			if (resolve_unit_spelling(name, current, full)) {
				add_unit_edge(g_reexports, get_identifier(current), get_identifier(full));
			}
		}
		else if (line_prefix(line, end, "import ", &rest)) {
			copy_directive_name(rest, end, name);
			char full[module_name_capacity];
			if (resolve_unit_spelling(name, current, full)) {
				add_unit_edge(g_plain_imports, get_identifier(current), get_identifier(full));
			}
		}
		else if (line_prefix(line, end, "module;", &rest)) {
		}
		else {
			break;
		}
		line = *end ? end + 1 : end;
	}
}

static bool skipped_scan_segment(const char *name) {
	static const char *names[] = { ".generated", "out", ".git", ".vs", ".vscode", ".claude", "vcpkg", "build", "node_modules", ".cache" };
	for (const char *skip : names) {
		if (strcmp(name, skip) == 0) return true;
	}
	return false;
}

static void scan_tree_for_units(const char *dir, int depth) {
	if (depth > 32) return;
	DIR *d = opendir(dir);
	if (!d) return;
	while (struct dirent *e = readdir(d)) {
		const char *name = e->d_name;
		if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) continue;
		if (skipped_scan_segment(name)) continue;
		char path[4096];
		const int written = snprintf(path, sizeof(path), "%s/%s", dir, name);
		if (written <= 0 || (size_t)written >= sizeof(path)) continue;
		struct stat st;
		if (stat(path, &st) != 0) continue;
		if (S_ISDIR(st.st_mode)) {
			scan_tree_for_units(path, depth + 1);
			continue;
		}
		const size_t length = strlen(name);
		if (length > 5 && strcmp(name + length - 5, ".cppm") == 0) {
			scan_unit_reexports(path);
		}
	}
	closedir(d);
}

static void ensure_reexport_graph() {
	if (g_reexport_scan_done) return;
	g_reexport_scan_done = true;
	g_reexports = new hash_map<tree, auto_vec<tree> *>();
	g_plain_imports = new hash_map<tree, auto_vec<tree> *>();
	g_known_units = new hash_set<tree>();
	g_unit_of_file = new hash_map<tree, tree>();
	for (size_t i = 0; i < g_root_count; ++i) {
		scan_tree_for_units(g_roots[i], 0);
	}
}

static auto_vec<tree> **unit_plain_edges(tree unit, const char *own) {
	if (!is_own_unit(IDENTIFIER_POINTER(unit), own)) return nullptr;
	return g_plain_imports->get(unit);
}

static void collect_closure(tree unit, hash_set<tree> &out, const char *own) {
	if (out.add(unit)) return;
	if (auto_vec<tree> **edges = g_reexports->get(unit)) {
		for (tree e : **edges) collect_closure(e, out, own);
	}
	if (auto_vec<tree> **edges = unit_plain_edges(unit, own)) {
		for (tree e : **edges) collect_closure(e, out, own);
	}
}

static bool closure_contains(tree import_name, tree used, hash_set<tree> &visited, const char *own) {
	if (import_name == used) return true;
	if (visited.add(import_name)) return false;
	if (auto_vec<tree> **edges = g_reexports->get(import_name)) {
		for (tree e : **edges) {
			if (closure_contains(e, used, visited, own)) return true;
		}
	}
	if (auto_vec<tree> **edges = unit_plain_edges(import_name, own)) {
		for (tree e : **edges) {
			if (closure_contains(e, used, visited, own)) return true;
		}
	}
	return false;
}

static void scan_module_declarations() {
	if (g_module_scan_done) return;
	g_module_scan_done = true;
	if (!ensure_source_tokens()) return;
	g_module_imports = new auto_vec<module_import>();
	const unsigned count = g_source_tokens->length();
	for (unsigned i = 0; i < count; ++i) {
		const source_token &token = (*g_source_tokens)[i];
		if (token.kind != source_token_kind::identifier) continue;
		const bool is_import = token_text_is(token, "import");
		if (!is_import && !token_text_is(token, "module")) continue;
		bool exported = false;
		if (!token_starts_line(token)) {
			if (i == 0) continue;
			const source_token &previous = (*g_source_tokens)[i - 1];
			if (previous.kind != source_token_kind::identifier) continue;
			if (!token_text_is(previous, "export") || !token_starts_line(previous)) continue;
			exported = true;
		}
		unsigned end = i + 1;
		while (end < count && (*g_source_tokens)[end].kind != source_token_kind::semicolon) ++end;
		if (end >= count || end == i + 1) continue;
		char name[module_name_capacity];
		copy_module_span((*g_source_tokens)[i + 1].start, (*g_source_tokens)[end - 1].finish, name);
		i = end;
		if (!name[0] || name[0] == '<' || name[0] == '"') continue;
		if (!is_import) {
			if (!g_current_module[0]) {
				copy_module_name(name, g_current_module);
				g_current_module_exported = exported;
			}
			continue;
		}
		module_import entry;
		entry.line = token.line;
		entry.exported = exported;
		copy_module_name(name, entry.name);
		g_module_imports->safe_push(entry);
	}
}

static void collect_file_names() {
	if (g_file_identifiers) return;
	g_file_identifiers = new hash_set<tree>();
	if (!ensure_source_tokens()) return;
	const int count = (int)g_source_tokens->length();
	for (int i = 0; i < count; ++i) {
		const bool statement_start = i == 0
			|| (*g_source_tokens)[i - 1].kind == source_token_kind::semicolon
			|| (*g_source_tokens)[i - 1].kind == source_token_kind::left_brace
			|| (*g_source_tokens)[i - 1].kind == source_token_kind::right_brace;
		if (statement_start && module_directive_at(i)) {
			while (i + 1 < count && (*g_source_tokens)[i].kind != source_token_kind::semicolon) {
				++i;
			}
			continue;
		}
		if (tree id = source_token_identifier(i)) {
			g_file_identifiers->add(id);
		}
	}
}

static bool name_used_in_main_file(tree ns, tree name) {
	if (!name || TREE_CODE(name) != IDENTIFIER_NODE) return false;
	collect_file_names();
	if (!g_file_identifiers->contains(name)) return false;
	while (ns && TREE_CODE(ns) == NAMESPACE_DECL && ns != global_namespace) {
		if (DECL_NAME(ns) && !DECL_NAMESPACE_INLINE_P(ns)) break;
		ns = CP_DECL_CONTEXT(ns);
	}
	if (!ns || TREE_CODE(ns) != NAMESPACE_DECL || ns == global_namespace) return true;
	tree scope = DECL_NAME(ns);
	if (!scope || TREE_CODE(scope) != IDENTIFIER_NODE) return true;
	return g_file_identifiers->contains(scope);
}

static bool importable_module_name(const char *name) {
	if (!name || !*name) return false;
	return name[0] != '<' && name[0] != '"' && name[0] != '.' && name[0] != '/';
}

static void add_name_module(hash_map<tree, auto_vec<tree> *> *map, tree name, tree module_id) {
	bool existed = false;
	auto_vec<tree> *&list = map->get_or_insert(name, &existed);
	if (!existed) list = new auto_vec<tree>();
	for (tree e : *list) {
		if (e == module_id) return;
	}
	list->safe_push(module_id);
}

static void note_name_file(tree name, location_t where) {
	if (where == UNKNOWN_LOCATION || in_main_file(where)) return;
	if (tree file = path_key(LOCATION_FILE(where))) {
		add_name_module(g_name_files, name, file);
	}
}

static void note_definition_files(tree name, tree decl) {
	if (!g_name_files || !name || TREE_CODE(name) != IDENTIFIER_NODE) return;
	if (!decl || !DECL_P(decl)) return;
	note_name_file(name, DECL_SOURCE_LOCATION(decl));
	tree inner = TREE_CODE(decl) == TEMPLATE_DECL ? DECL_TEMPLATE_RESULT(decl) : decl;
	if (!inner || TREE_CODE(inner) != TYPE_DECL) return;
	tree type = TREE_TYPE(inner);
	if (!type || !CLASS_TYPE_P(type) || !COMPLETE_TYPE_P(type)) return;
	for (tree member = TYPE_FIELDS(type); member; member = DECL_CHAIN(member)) {
		if (DECL_P(member)) note_name_file(name, DECL_SOURCE_LOCATION(member));
	}
}

static void note_used_modules(tree name, unsigned base, unsigned span) {
	if (!g_name_sweep || !name || !base) return;
	for (; span; ++base, --span) {
		const char *mod = module_name(base, true);
		if (!importable_module_name(mod)) continue;
		add_name_module(g_name_sweep, name, get_identifier(mod));
	}
}

static void note_decl_origin(tree decl) {
	if (!g_name_precise || !decl || !DECL_P(decl)) return;
	tree id = DECL_NAME(decl);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE) return;
	const int index = get_originating_module(decl, false);
	if (index <= 0) {
		tree context = CP_DECL_CONTEXT(decl);
		if (!context || TREE_CODE(context) != NAMESPACE_DECL) return;
		const location_t where = DECL_SOURCE_LOCATION(decl);
		if (in_main_file(where)) {
			g_name_local->add(id);
			return;
		}
		note_definition_files(id, decl);
		return;
	}
	const char *mod = module_name((unsigned)index, true);
	if (!importable_module_name(mod)) return;
	add_name_module(g_name_precise, id, get_identifier(mod));
}

static bool has_module(const auto_vec<tree> &list, tree module_id) {
	for (tree e : list) {
		if (e == module_id) return true;
	}
	return false;
}

static void push_unique_module(auto_vec<tree> &out, tree module_id) {
	if (has_module(out, module_id)) return;
	out.safe_push(module_id);
}

static bool is_own_partition(tree module_id, const char *own) {
	const char *name = IDENTIFIER_POINTER(module_id);
	const size_t length = strlen(own);
	return strncmp(name, own, length) == 0 && name[length] == ':';
}

static void collect_used_modules(hash_set<tree> &reachable, auto_vec<tree> &firm, auto_vec<tree> &loose, const char *own) {
	hash_set<tree> settled;
	for (hash_map<tree, auto_vec<tree> *>::iterator it = g_name_precise->begin(); it != g_name_precise->end(); ++it) {
		bool external = false;
		for (tree m : *(*it).second) {
			if (!reachable.contains(m)) continue;
			if (is_own_partition(m, own)) {
				push_unique_module(loose, m);
				continue;
			}
			push_unique_module(firm, m);
			external = true;
		}
		if (external) settled.add((*it).first);
	}
	for (hash_map<tree, auto_vec<tree> *>::iterator it = g_name_sweep->begin(); it != g_name_sweep->end(); ++it) {
		const tree name = (*it).first;
		const bool suppressed = settled.contains(name) || g_name_local->contains(name);
		for (tree m : *(*it).second) {
			if (!reachable.contains(m)) continue;
			if (suppressed && !is_own_partition(m, own)) continue;
			push_unique_module(loose, m);
		}
	}
}

static void emit_unused_imports() {
	if (!g_name_sweep || !main_input_filename || !main_file_under_root()) return;
	scan_module_declarations();
	if (!g_module_imports || g_module_imports->is_empty()) return;
	ensure_reexport_graph();

	for (hash_map<tree, auto_vec<tree> *>::iterator it = g_name_files->begin(); it != g_name_files->end(); ++it) {
		auto_vec<tree> units;
		for (tree file : *(*it).second) {
			if (tree *unit = g_unit_of_file->get(file)) push_unique_module(units, *unit);
		}
		if (units.is_empty()) continue;
		hash_map<tree, auto_vec<tree> *> *target = units.length() == 1 ? g_name_precise : g_name_sweep;
		for (tree unit : units) {
			add_name_module(target, (*it).first, unit);
		}
	}

	char own[module_name_capacity];
	primary_of(g_current_module, own);

	const unsigned count = g_module_imports->length();
	auto_vec<bool> contributes;
	contributes.safe_grow_cleared(count);
	hash_set<tree> reachable;
	for (unsigned i = 0; i < count; ++i) {
		const module_import &entry = (*g_module_imports)[i];
		if (entry.exported) continue;
		char full[module_name_capacity];
		resolve_import(entry.name, full);
		collect_closure(get_identifier(full), reachable, own);
	}
	auto_vec<tree> firm_modules;
	auto_vec<tree> loose_modules;
	collect_used_modules(reachable, firm_modules, loose_modules, own);
	auto_vec<bool> contaminated;
	contaminated.safe_grow_cleared(count);

	for (unsigned i = 0; i < count; ++i) {
		const module_import &entry = (*g_module_imports)[i];
		if (entry.exported) continue;
		char full[module_name_capacity];
		resolve_import(entry.name, full);
		const tree candidate = get_identifier(full);
		for (tree used : firm_modules) {
			hash_set<tree> visited;
			if (!closure_contains(candidate, used, visited, own)) continue;
			contributes[i] = true;
			break;
		}
		for (tree used : loose_modules) {
			hash_set<tree> visited;
			if (!closure_contains(candidate, used, visited, own)) continue;
			contributes[i] = true;
			contaminated[i] = true;
			break;
		}
	}

	for (unsigned i = 0; i < count; ++i) {
		const module_import &entry = (*g_module_imports)[i];
		if (entry.exported) continue;
		if (!contributes[i]) {
			out_printf("GSEIMPORT\t%s\t%d\t%s\n", main_input_filename, entry.line, entry.name);
			continue;
		}
		char full[module_name_capacity];
		resolve_import(entry.name, full);
		tree import_id = get_identifier(full);
		if (contaminated[i] || is_own_unit(full, own)) continue;
		auto_vec<tree> narrowed;
		bool direct = false;
		for (tree used : firm_modules) {
			hash_set<tree> visited;
			if (!closure_contains(import_id, used, visited, own)) continue;
			char unit[module_name_capacity];
			primary_of(IDENTIFIER_POINTER(used), unit);
			if (strcmp(unit, full) == 0 || strcmp(unit, own) == 0) {
				direct = true;
				break;
			}
			unsigned at = 0;
			bool present = false;
			for (; at < narrowed.length(); ++at) {
				const int order = strcmp(IDENTIFIER_POINTER(narrowed[at]), unit);
				if (order == 0) present = true;
				if (order >= 0) break;
			}
			if (!present) narrowed.safe_insert(at, get_identifier(unit));
		}
		if (direct || narrowed.is_empty()) continue;
		out_printf("GSEIMPORT\t%s\t%d\t%s\t", main_input_filename, entry.line, entry.name);
		for (unsigned n = 0; n < narrowed.length(); ++n) {
			out_printf("%s%s", n ? " " : "", IDENTIFIER_POINTER(narrowed[n]));
		}
		out_printf("\n");
	}
}

static void walk_bind_expr(tree bind) {
	int closing = source_token_at(EXPR_LOCATION(bind), source_token_kind::right_brace);
	int opening = closing >= 0 ? (*g_source_tokens)[closing].pair : -1;
	if (opening >= 0) {
		(*g_source_tokens)[opening].binding_scope = true;
	}
	const unsigned start = g_local_decls ? g_local_decls->length() : 0;
	for (tree decl = BIND_EXPR_VARS(bind); decl; decl = DECL_CHAIN(decl)) {
		note_local_decl(decl, closing);
		if (g_local_decls && DECL_P(decl)) {
			g_local_decls->safe_push(decl);
		}
	}
	tree body = BIND_EXPR_BODY(bind);
	if (body) {
		walk_expr_tree(&body);
	}
	if (opening >= 0) {
		scan_binding_type_qualifiers(opening, closing);
	}
	if (g_local_decls) {
		g_local_decls->truncate(start);
	}
}

static bool function_body_braces(tree fndecl, int *out_open, int *out_close) {
	if (!fndecl || !in_main_file(DECL_SOURCE_LOCATION(fndecl)) || !ensure_source_tokens()) {
		return false;
	}
	const int anchor = source_token_at(DECL_SOURCE_LOCATION(fndecl), source_token_kind::identifier);
	if (anchor < 0) {
		return false;
	}
	int parens = 0;
	for (int i = anchor; i < (int)g_source_tokens->length(); ++i) {
		const source_token_kind k = (*g_source_tokens)[i].kind;
		if (k == source_token_kind::left_paren) {
			++parens;
		}
		else if (k == source_token_kind::right_paren) {
			if (parens > 0) --parens;
		}
		else if (parens == 0 && k == source_token_kind::semicolon) {
			return false;
		}
		else if (parens == 0 && k == source_token_kind::left_brace) {
			const int close = (*g_source_tokens)[i].pair;
			if (close <= i) {
				return false;
			}
			*out_open = i;
			*out_close = close;
			return true;
		}
	}
	return false;
}

static void scan_function_body_tokens(tree fndecl) {
	int open = -1;
	int close = -1;
	if (function_body_braces(fndecl, &open, &close)) {
		scan_binding_type_qualifiers(open, close, false);
	}
}

static void walk_function_body(tree fndecl, tree body) {
	auto_vec<tree, 32> locals;
	auto_vec<tree, 32> *previous_decls = g_local_decls;
	tree previous_function = g_function;
	const unsigned start = previous_decls ? previous_decls->length() : 0;
	if (!g_local_decls) {
		g_local_decls = &locals;
	}
	g_function = fndecl;
	for (tree param = DECL_ARGUMENTS(fndecl); param; param = DECL_CHAIN(param)) {
		if (DECL_P(param)) {
			g_local_decls->safe_push(param);
		}
	}
	walk_expr_tree(&body);
	scan_function_body_tokens(fndecl);
	g_local_decls->truncate(start);
	g_function = previous_function;
	g_local_decls = previous_decls;
}

static void walk_with_anchor(tree node, location_t anchor) {
	location_t previous_anchor = g_use_anchor;
	g_use_anchor = anchor;
	walk_expr_tree(&node);
	g_use_anchor = previous_anchor;
}

static tree walk_cb(tree *tp, int *walk_subtrees, void *) {
	tree t = *tp;
	if (!t) return NULL_TREE;

	if (location_wrapper_p(t)) {
		tree inner = tree_strip_any_location_wrapper(t);
		if (inner && DECL_P(inner)) {
			emit_decl(inner, EXPR_LOCATION(t));
			emit_ref(EXPR_LOCATION(t), inner, ident_len(inner));
			emit_qual(EXPR_LOCATION(t), inner);
		}
		*walk_subtrees = 0;
		return NULL_TREE;
	}

	switch (TREE_CODE(t)) {
		case BIND_EXPR: {
			walk_bind_expr(t);
			*walk_subtrees = 0;
			break;
		}
		case DECL_EXPR: {
			tree decl = DECL_EXPR_DECL(t);
			if (g_local_decls && decl && DECL_P(decl) && !DECL_ARTIFICIAL(decl)) {
				g_local_decls->safe_push(decl);
			}
			emit_decl(decl, DECL_SOURCE_LOCATION(decl));
			if (decl && TREE_CODE(decl) == VAR_DECL) {
				tree init = DECL_INITIAL(decl);
				if (init) {
					walk_with_anchor(init, DECL_SOURCE_LOCATION(decl));
					scan_decl_designators(decl, init);
					maybe_emit_deducible_decl_targs(decl, init);
				}
			}
			else if (decl && TREE_CODE(decl) == TYPE_DECL) {
				if (real_type_decl(decl) && in_main_file(DECL_SOURCE_LOCATION(decl))) {
					process_type_decl(decl);
					if (g_local_decls) g_local_decls->safe_push(decl);
				}
				tree aliased = TREE_TYPE(decl);
				if (aliased && TREE_CODE(aliased) == DECLTYPE_TYPE) {
					tree expr = DECLTYPE_TYPE_EXPR(aliased);
					if (expr) walk_expr_tree(&expr);
				}
				if (aliased && TREE_CODE(aliased) == TYPENAME_TYPE) {
					emit_type_name_at(DECL_SOURCE_LOCATION(decl), aliased);
				}
			}
			break;
		}
		case RANGE_FOR_STMT: {
			if (tree decl = RANGE_FOR_DECL(t); decl && DECL_P(decl)) {
				emit_decl(decl, DECL_SOURCE_LOCATION(decl));
			}
			break;
		}
		case COMPONENT_REF: {
			tree field = TREE_OPERAND(t, 1);
			location_t highlight = EXPR_LOCATION(t);
			if (highlight == UNKNOWN_LOCATION) highlight = g_use_anchor;
			if (field && TREE_CODE(field) == FIELD_DECL && !DECL_ARTIFICIAL(field)) {
				if (tree source = coroutine_frame_source_decl(field)) {
					emit_at_name(highlight, kind_of(source), DECL_NAME(source));
					emit_ref(highlight, source, ident_len(source));
				}
				else {
					emit_at_name(highlight, "member", DECL_NAME(field));
					emit_member_ref(highlight, field);
				}
			}
			else if (field && TREE_CODE(field) == IDENTIFIER_NODE && IDENTIFIER_LENGTH(field) > 0) {
				emit_at_name(highlight, "member", field);
			}
			break;
		}
		case CALL_EXPR: {
			maybe_emit_deducible_initialized_targs(t);
			tree fn = CALL_EXPR_FN(t);
			location_t use = fn ? EXPR_LOCATION(fn) : UNKNOWN_LOCATION;
			if (fn) fn = tree_strip_any_location_wrapper(fn);
			if (fn && TREE_CODE(fn) == ADDR_EXPR) fn = TREE_OPERAND(fn, 0);
			if (fn) fn = tree_strip_any_location_wrapper(fn);
			if (fn && TREE_CODE(fn) == FUNCTION_DECL && !DECL_ARTIFICIAL(fn) && !DECL_OVERLOADED_OPERATOR_P(fn)) {
				tree fnid = DECL_NAME(fn);
				bool synth_callee = fnid && TREE_CODE(fnid) == IDENTIFIER_NODE && IDENTIFIER_LENGTH(fnid) >= 2 && IDENTIFIER_POINTER(fnid)[0] == '_' && IDENTIFIER_POINTER(fnid)[1] == '_';
				if (!synth_callee) {
					if (use == UNKNOWN_LOCATION) use = EXPR_LOCATION(t);
					location_t highlight = use;
					if (highlight == UNKNOWN_LOCATION && call_expr_nargs(t) > 0 && CALL_EXPR_ARG(t, 0)) {
						highlight = EXPR_LOCATION(CALL_EXPR_ARG(t, 0));
					}
					if (highlight == UNKNOWN_LOCATION) highlight = g_use_anchor;
					emit_at_name(highlight, "function", DECL_NAME(fn));
					emit_call_ref(use, fn, ident_len(fn));
					emit_qual(use, fn);
					maybe_emit_deducible_template_args(t, fn, use);
				}
			}
			else if (tree id = callee_identifier(fn)) {
				const bool is_operator = IDENTIFIER_LENGTH(id) >= 8 && strncmp(IDENTIFIER_POINTER(id), "operator", 8) == 0;
				if (!is_operator && TREE_CODE(id) == IDENTIFIER_NODE && IDENTIFIER_LENGTH(id) > 0) {
					if (use == UNKNOWN_LOCATION) use = EXPR_LOCATION(t);
					location_t highlight = use;
					if (highlight == UNKNOWN_LOCATION && call_expr_nargs(t) > 0 && CALL_EXPR_ARG(t, 0)) {
						highlight = EXPR_LOCATION(CALL_EXPR_ARG(t, 0));
					}
					if (highlight == UNKNOWN_LOCATION) highlight = g_use_anchor;
					emit_at_name(highlight, "function", id);
					if (tree cd = callee_decl(fn)) {
						emit_call_ref(use, cd, (int)IDENTIFIER_LENGTH(id));
						emit_qual(use, cd);
					}
				}
			}
			const location_t call_anchor = use != UNKNOWN_LOCATION ? use : EXPR_LOCATION(t);
			if (call_anchor != UNKNOWN_LOCATION) {
				if (tree fn_expr = CALL_EXPR_FN(t)) {
					walk_with_anchor(fn_expr, call_anchor);
				}
				for (int i = 0; i < call_expr_nargs(t); ++i) {
					if (tree arg = CALL_EXPR_ARG(t, i)) {
						walk_with_anchor(arg, call_anchor);
					}
				}
				*walk_subtrees = 0;
			}
			break;
		}
		case TEMPLATE_ID_EXPR: {
			tree id = callee_identifier(t);
			const char *k = template_id_kind(t);
			if (k && id && TREE_CODE(id) == IDENTIFIER_NODE && IDENTIFIER_LENGTH(id) > 0) {
				emit_at_name(EXPR_LOCATION(t), k, id);
				if (tree td = template_id_decl(t)) {
					expanded_location dx = expand_cached(DECL_SOURCE_LOCATION(td));
					if (dx.file && dx.line > 0 && under_root_cached(dx.file))
						emit_call_ref(EXPR_LOCATION(t), td, (int)IDENTIFIER_LENGTH(id));
					emit_qual(EXPR_LOCATION(t), td);
				}
			}
			if (tree args = TREE_OPERAND(t, 1); args && TREE_CODE(args) == TREE_VEC) {
				location_t anchor = EXPR_LOCATION(t) != UNKNOWN_LOCATION ? EXPR_LOCATION(t) : g_use_anchor;
				for (int i = 0; i < TREE_VEC_LENGTH(args); ++i) {
					tree a = TREE_VEC_ELT(args, i);
					if (a && TYPE_P(a)) {
						emit_type_name_at(anchor, a);
					}
				}
			}
			break;
		}
		case STATIC_CAST_EXPR:
		case CONST_CAST_EXPR:
		case DYNAMIC_CAST_EXPR:
		case REINTERPRET_CAST_EXPR:
		case CAST_EXPR: {
			location_t anchor = EXPR_LOCATION(t) != UNKNOWN_LOCATION ? EXPR_LOCATION(t) : g_use_anchor;
			emit_type_name_at(anchor, TREE_TYPE(t));
			break;
		}
		case SCOPE_REF: {
			tree name = TREE_OPERAND(t, 1);
			location_t highlight = EXPR_LOCATION(t);
			if (highlight == UNKNOWN_LOCATION) highlight = g_use_anchor;
			if (name && DECL_P(name) && !DECL_ARTIFICIAL(name)) {
				emit_at_name(highlight, kind_of(name), DECL_NAME(name));
				emit_qual(EXPR_LOCATION(t), name);
			}
			else if (name && TREE_CODE(name) == IDENTIFIER_NODE && IDENTIFIER_LENGTH(name) > 0)
				emit_at_name(highlight, "member", name);
			break;
		}
		case ADDR_EXPR:
		case NOP_EXPR:
		case CONVERT_EXPR:
		case NON_LVALUE_EXPR:
		case VIEW_CONVERT_EXPR: {
			tree op = TREE_OPERAND(t, 0);
			if (op && DECL_P(op) && !DECL_ARTIFICIAL(op)) {
				location_t highlight = EXPR_LOCATION(t);
				if (highlight == UNKNOWN_LOCATION) highlight = g_use_anchor;
				const char *k = kind_of(op);
				if (k) {
					emit_at_name(highlight, k, DECL_NAME(op));
					if (EXPR_LOCATION(t) != UNKNOWN_LOCATION) emit_qual(EXPR_LOCATION(t), op);
				}
			}
			break;
		}
		case REQUIRES_EXPR: {
			for (tree parm = REQUIRES_EXPR_PARMS(t); parm; parm = DECL_CHAIN(parm)) {
				if (DECL_P(parm)) {
					emit_decl(parm, DECL_SOURCE_LOCATION(parm));
					if (g_local_decls) g_local_decls->safe_push(parm);
				}
			}
			break;
		}
		case CONSTRUCTOR: {
			tree type = TREE_TYPE(t);
			if (type && RECORD_OR_UNION_TYPE_P(type) && CONSTRUCTOR_NELTS(t) > 0 && !g_index_only && ensure_source_tokens()) {
				location_t inner = UNKNOWN_LOCATION;
				tree probe = t;
				walk_tree_without_duplicates(&probe, first_loc_cb, &inner);
				/* The nearest located subexpression can sit inside a nested
				   lambda body, whose own brace would otherwise be mistaken for
				   the initializer list; an all-constant list has no located
				   subexpression at all, so fall back to the anchor of the
				   expression that owns it and search forward instead.  */
				const location_t anchor = inner != UNKNOWN_LOCATION ? inner : g_use_anchor;
				if (anchor != UNKNOWN_LOCATION) {
					const int at = source_token_lower_bound(anchor);
					int open = -1;
					for (int index = at, guard = 0; index >= 0 && guard < 256; --index, ++guard) {
						const source_token &candidate = (*g_source_tokens)[index];
						if (candidate.kind == source_token_kind::left_brace && candidate.pair > at && designator_list_p(index, type)) {
							open = index;
							break;
						}
					}
					for (int index = at, guard = 0; open < 0 && index < (int)g_source_tokens->length() && guard < 32; ++index, ++guard) {
						const source_token &candidate = (*g_source_tokens)[index];
						if (candidate.kind == source_token_kind::semicolon) {
							break;
						}
						if (candidate.kind == source_token_kind::left_brace && candidate.pair > index && designator_list_p(index, type)) {
							open = index;
						}
					}
					if (open >= 0) {
						scan_designators(open, type);
					}
				}
			}
			maybe_emit_deducible_class_targs(t);
			break;
		}
		case LAMBDA_EXPR: {
			// The lambda's operator() is walked by its own on_pre_genericize pass, where
			// source locations are still intact. Walking it here (from the enclosing body)
			// would traverse the already-lowered tree and emit garbage-located tokens.
			break;
		}
		default:
			if (TREE_CODE(t) == AGGR_INIT_EXPR) {
				maybe_emit_deducible_class_targs(t);
			}
			if (TREE_CODE(t) == INIT_EXPR) {
				maybe_emit_deducible_initialized_targs(t);
			}
			if (g_use_anchor != UNKNOWN_LOCATION && DECL_P(t) && !DECL_ARTIFICIAL(t) && (TREE_CODE(t) == FUNCTION_DECL || TREE_CODE(t) == VAR_DECL || TREE_CODE(t) == CONST_DECL)) {
				emit_at_name(g_use_anchor, kind_of(t), DECL_NAME(t));
				emit_qual(g_use_anchor, t);
			}
			else if (EXPR_P(t) && EXPR_LOCATION(t) != UNKNOWN_LOCATION) {
				const location_t anchor = EXPR_LOCATION(t);
				const int operands = cp_tree_operand_length(t);
				for (int i = 0; i < operands; ++i) {
					tree operand = TREE_OPERAND(t, i);
					if (operand) {
						walk_with_anchor(operand, anchor);
					}
				}
				*walk_subtrees = 0;
			}
			break;
	}
	return NULL_TREE;
}

static bool is_synthesized_special(tree fndecl) {
	if (DECL_ARTIFICIAL(fndecl)) return true;
	tree id = DECL_NAME(fndecl);
	if (id && TREE_CODE(id) == IDENTIFIER_NODE && IDENTIFIER_LENGTH(id) >= 2) {
		const char *s = IDENTIFIER_POINTER(id);
		if (s[0] == '_' && s[1] == '_') return true;
	}
	return false;
}

static bool is_coroutine_actor(tree fndecl) {
	if (!fndecl || TREE_CODE(fndecl) != FUNCTION_DECL || !DECL_LANG_SPECIFIC(fndecl)) return false;
	if (!DECL_COROUTINE_P(fndecl) || DECL_RAMP_P(fndecl)) return false;
	tree ramp = DECL_RAMP_FN(fndecl);
	return ramp && DECL_ACTOR_FN(ramp) == fndecl;
}

static bool is_lambda_op(tree fndecl) {
	if (!fndecl || TREE_CODE(fndecl) != FUNCTION_DECL) return false;
	tree ctx = DECL_CONTEXT(fndecl);
	return ctx && TYPE_P(ctx) && LAMBDA_TYPE_P(ctx);
}

static bool is_user_structor(tree fndecl) {
	if (!fndecl || TREE_CODE(fndecl) != FUNCTION_DECL || DECL_ARTIFICIAL(fndecl)) return false;
	if (!DECL_CONSTRUCTOR_P(fndecl) && !DECL_DESTRUCTOR_P(fndecl)) return false;
	return !DECL_CLONED_FUNCTION_P(fndecl);
}

/* A capture with an initializer introduces a name that survives only as a
   closure field: the lowered body refers to the field, never to the source
   position that declared it.  Left alone the name is uncoloured and the
   qualified-name scanner is free to resolve it against an unrelated namespace,
   so claim the span here — closures are genericized before the body that owns
   them, which is before that scanner runs.  */
static void emit_lambda_captures(tree closure_type) {
	if (!closure_type || !TYPE_P(closure_type) || !LAMBDA_TYPE_P(closure_type)) {
		return;
	}
	tree lambda = CLASSTYPE_LAMBDA_EXPR(closure_type);
	if (!lambda) {
		return;
	}
	for (tree capture = LAMBDA_EXPR_CAPTURE_LIST(lambda); capture; capture = TREE_CHAIN(capture)) {
		tree field = TREE_PURPOSE(capture);
		if (!field || TREE_CODE(field) != FIELD_DECL) {
			continue;
		}
		tree id = DECL_NAME(field);
		if (!id || TREE_CODE(id) != IDENTIFIER_NODE || IDENTIFIER_LENGTH(id) <= 0) {
			continue;
		}
		tree init = TREE_VALUE(capture);
		if (init) {
			init = tree_strip_any_location_wrapper(init);
			if (init && (TREE_CODE(init) == ADDR_EXPR || TREE_CODE(init) == INDIRECT_REF)) {
				init = tree_strip_any_location_wrapper(TREE_OPERAND(init, 0));
			}
		}
		if (init && DECL_P(init) && DECL_NAME(init) == id) {
			continue;
		}
		const int len = (int)IDENTIFIER_LENGTH(id);
		int line = 0;
		int col = 0;
		if (!locate_name(DECL_SOURCE_LOCATION(field), IDENTIFIER_POINTER(id), len, &line, &col)) {
			continue;
		}
		if (type_ref_already_emitted(line, col, len)) {
			continue;
		}
		if (!g_index_only) {
			out_printf("GSETOK\t%d\t%d\t%d\tvariable\n", line, col, len);
		}
		if (main_file_under_root()) {
			emit_ref_at(main_input_filename, line, col, field, len);
		}
	}
}

static void on_pre_genericize(void *gcc_data, void *) {
	tree fndecl = (tree)gcc_data;
	if (!fndecl || TREE_CODE(fndecl) != FUNCTION_DECL) return;
	if (is_synthesized_special(fndecl) && !is_coroutine_actor(fndecl) && !is_lambda_op(fndecl) && !is_user_structor(fndecl)) return;
	if (is_lambda_op(fndecl)) {
		emit_lambda_captures(DECL_CONTEXT(fndecl));
	}
	for (tree p = DECL_ARGUMENTS(fndecl); p; p = DECL_CHAIN(p)) {
		emit_decl(p, DECL_SOURCE_LOCATION(p));
	}
	tree body = DECL_SAVED_TREE(fndecl);
	if (body) {
		if (g_walked && g_walked->add(body_walk_identity(fndecl))) return;
		tree prev_scope = g_scope;
		g_scope = enclosing_namespace(fndecl);
		walk_function_body(fndecl, body);
		complete_function(fndecl, body);
		g_scope = prev_scope;
	}
}

static void process_decl(tree d);
static void walk_annotations(tree decl);

static void emit_type_members(tree type) {
	if (!type || !TYPE_P(type)) return;
	if (RECORD_OR_UNION_TYPE_P(type)) {
		for (tree f = TYPE_FIELDS(type); f; f = DECL_CHAIN(f)) {
			if (TREE_CODE(f) == TYPE_DECL && DECL_SELF_REFERENCE_P(f)) continue;
			walk_fn_default_args(f);
			process_decl(f);
		}
	} else if (TREE_CODE(type) == ENUMERAL_TYPE) {
		for (tree v = TYPE_VALUES(type); v; v = TREE_CHAIN(v)) {
			tree cst = TREE_VALUE(v);
			if (cst && TREE_CODE(cst) == CONST_DECL) {
				emit_sym(cst);
				emit_decl(cst, DECL_SOURCE_LOCATION(cst));
				scan_enumerator_annotations(cst);
				walk_annotations(cst);
			}
		}
	}
}

static void process_type_decl(tree d) {
	if (!d || TREE_CODE(d) != TYPE_DECL || DECL_SELF_REFERENCE_P(d)) return;
	emit_type(d);
	tree t = TREE_TYPE(d);
	if (t && TYPE_P(t) && TYPE_NAME(t) == d && in_main_file(DECL_SOURCE_LOCATION(d))) {
		if (RECORD_OR_UNION_TYPE_P(t)) {
			if (tree binfo = TYPE_BINFO(t)) {
				for (int i = 0; i < BINFO_N_BASE_BINFOS(binfo); ++i) {
					tree base = BINFO_TYPE(BINFO_BASE_BINFO(binfo, i));
					if (base && TREE_CODE(base) == TYPENAME_TYPE) {
						emit_type_name_at(DECL_SOURCE_LOCATION(d), base);
					}
				}
			}
		}
		emit_type_members(t);
	}
}

static void emit_fn_params(tree fn) {
	if (!fn || TREE_CODE(fn) != FUNCTION_DECL) return;
	for (tree p = DECL_ARGUMENTS(fn); p; p = DECL_CHAIN(p))
		emit_decl(p, DECL_SOURCE_LOCATION(p));
}

static void walk_attr_annotations(tree attrs) {
	for (tree a = attrs; a; a = TREE_CHAIN(a)) {
		if (!annotation_p(a)) {
			continue;
		}
		tree value = TREE_VALUE(a);
		if (!value) {
			continue;
		}
		walk_expr_tree(&value);
	}
}

static void walk_annotations(tree decl) {
	if (!decl) return;
	switch (TREE_CODE(decl)) {
		case FIELD_DECL:
		case VAR_DECL:
		case FUNCTION_DECL:
		case CONST_DECL:
			walk_attr_annotations(DECL_ATTRIBUTES(decl));
			break;
		case TYPE_DECL: {
			walk_attr_annotations(DECL_ATTRIBUTES(decl));
			tree t = TREE_TYPE(decl);
			if (t && TYPE_P(t) && TYPE_NAME(t) == decl) {
				walk_attr_annotations(TYPE_ATTRIBUTES(t));
			}
			break;
		}
		default:
			break;
	}
}

static void process_decl(tree d) {
	if (!d || !DECL_P(d)) return;
	tree wrapping_tmpl = NULL_TREE;
	if (TREE_CODE(d) == TEMPLATE_DECL) {
		wrapping_tmpl = d;
		emit_template_params(d);
		for (tree spec = DECL_TEMPLATE_SPECIALIZATIONS(d); spec; spec = TREE_CHAIN(spec)) {
			tree spec_tmpl = TREE_VALUE(spec);
			if (!spec_tmpl || TREE_CODE(spec_tmpl) != TEMPLATE_DECL || !in_main_file(DECL_SOURCE_LOCATION(spec_tmpl))) {
				continue;
			}
			emit_template_params(spec_tmpl);
			tree spec_result = DECL_TEMPLATE_RESULT(spec_tmpl);
			if (spec_result && TREE_CODE(spec_result) == TYPE_DECL && !DECL_SELF_REFERENCE_P(spec_result)) {
				scan_declaration_type_qualifiers(spec_result, spec_tmpl);
			}
		}
		tree r = DECL_TEMPLATE_RESULT(d);
		if (!r || !DECL_P(r)) return;
		if ((TREE_CODE(r) == FUNCTION_DECL || TREE_CODE(r) == VAR_DECL) && DECL_SOURCE_LOCATION(d) != DECL_SOURCE_LOCATION(r)) {
			scan_declaration_type_qualifiers(d, d);
			emit_at_name(DECL_SOURCE_LOCATION(d), kind_of(r), DECL_NAME(d));
		}
		d = r;
	}
	if (TREE_CODE(d) != TYPE_DECL || !DECL_SELF_REFERENCE_P(d)) {
		scan_declaration_type_qualifiers(d, wrapping_tmpl);
	}
	walk_annotations(d);
	if (TREE_CODE(d) == CONCEPT_DECL) {
		emit_concept(d);
		return;
	}
	emit_sym(d);
	if (TREE_CODE(d) == TYPE_DECL) {
		if (tree aliased = TREE_TYPE(d); aliased && TREE_CODE(aliased) == TYPENAME_TYPE) {
			emit_type_name_at(DECL_SOURCE_LOCATION(d), aliased);
		}
		process_type_decl(d);
	}
	else {
		emit_decl(d, DECL_SOURCE_LOCATION(d));
		walk_fn_default_args(d);
		emit_fn_params(d);
	}
}

static void walk_template_bodies(tree decl);

static tree body_walk_identity(tree fndecl) {
	if (fndecl && TREE_CODE(fndecl) == FUNCTION_DECL && DECL_CLONED_FUNCTION_P(fndecl)) {
		if (tree origin = DECL_CLONED_FUNCTION(fndecl)) return origin;
	}
	return fndecl;
}

static void walk_fn_body(tree fndecl) {
	if (!fndecl || TREE_CODE(fndecl) != FUNCTION_DECL) return;
	if (!in_main_file(DECL_SOURCE_LOCATION(fndecl))) return;
	if (g_walked && g_walked->add(body_walk_identity(fndecl))) return;
	tree prev_scope = g_scope;
	g_scope = enclosing_namespace(fndecl);
	for (tree p = DECL_ARGUMENTS(fndecl); p; p = DECL_CHAIN(p)) {
		emit_decl(p, DECL_SOURCE_LOCATION(p));
	}
	tree body = DECL_SAVED_TREE(fndecl);
	if (body) {
		walk_function_body(fndecl, body);
		complete_function(fndecl, body);
	}
	g_scope = prev_scope;
}

static void walk_record_members(tree type) {
	if (!type || !TYPE_P(type) || !RECORD_OR_UNION_TYPE_P(type)) return;
	for (tree f = TYPE_FIELDS(type); f; f = DECL_CHAIN(f))
		walk_template_bodies(f);
}

static void walk_template_bodies(tree decl) {
	if (!decl || !DECL_P(decl)) return;
	if (!in_main_file(DECL_SOURCE_LOCATION(decl))) return;
	switch (TREE_CODE(decl)) {
		case TEMPLATE_DECL: {
			tree r = DECL_TEMPLATE_RESULT(decl);
			if (tree ci = get_constraints(r ? r : decl)) {
				tree treqs = CI_TEMPLATE_REQS(ci);
				tree dreqs = CI_DECLARATOR_REQS(ci);
				if (treqs) walk_expr_tree(&treqs);
				if (dreqs) walk_expr_tree(&dreqs);
			}
			if (r) walk_template_bodies(r);
			break;
		}
		case FUNCTION_DECL:
			walk_fn_body(decl);
			break;
		case CONCEPT_DECL: {
			tree init = DECL_INITIAL(decl);
			if (init) walk_expr_tree(&init);
			break;
		}
		case TYPE_DECL: {
			if (DECL_SELF_REFERENCE_P(decl)) break;
			tree t = TREE_TYPE(decl);
			if (t && TYPE_P(t) && TYPE_NAME(t) == decl && RECORD_OR_UNION_TYPE_P(t))
				walk_record_members(t);
			break;
		}
		case VAR_DECL: {
			tree init = DECL_INITIAL(decl);
			if (init) walk_with_anchor(init, DECL_SOURCE_LOCATION(decl));
			break;
		}
		default:
			break;
	}
}

static void note_binding_files(tree name, tree slot_bind) {
	if (!g_name_files || !name || TREE_CODE(name) != IDENTIFIER_NODE) return;
	note_definition_files(name, MAYBE_STAT_TYPE(slot_bind));
	for (ovl_iterator it(MAYBE_STAT_DECL(slot_bind)); it; ++it) {
		note_definition_files(name, *it);
	}
}

static void walk_ns(tree ns) {
	if (!ns || TREE_CODE(ns) != NAMESPACE_DECL) return;
	if (g_visited_ns && g_visited_ns->add(ns)) return;
	if (cp_binding_level *lvl = NAMESPACE_LEVEL(ns)) {
		for (tree d = lvl->names; d; d = DECL_CHAIN(d)) {
			if (!DECL_P(d)) continue;
			process_decl(d);
			walk_template_bodies(d);
			if (TREE_CODE(d) == NAMESPACE_DECL && d != ns)
				walk_ns(d);
		}
	}
	hash_table<named_decl_hash> *bindings = DECL_NAMESPACE_BINDINGS(ns);
	if (!bindings) return;
	tree bind;
	hash_table<named_decl_hash>::iterator hti;
	FOR_EACH_HASH_TABLE_ELEMENT (*bindings, bind, tree, hti) {
		if (!bind) continue;
		if (TREE_CODE(bind) == NAMESPACE_DECL) {
			walk_ns(bind);
		}
		else if (TREE_CODE(bind) == BINDING_VECTOR) {
			const unsigned clusters = BINDING_VECTOR_NUM_CLUSTERS(bind);
			for (unsigned c = 0; c < clusters; ++c) {
				binding_cluster &cl = BINDING_VECTOR_CLUSTER(bind, c);
				for (unsigned s = 0; s < BINDING_VECTOR_SLOTS_PER_CLUSTER; ++s) {
					if (cl.slots[s].is_lazy()) continue;
					tree slot_bind = cl.slots[s].u.binding;
					if (!slot_bind) continue;
					if (TREE_CODE(slot_bind) == NAMESPACE_DECL) {
						walk_ns(slot_bind);
						continue;
					}
					if (name_used_in_main_file(ns, BINDING_VECTOR_NAME(bind))) {
						note_used_modules(BINDING_VECTOR_NAME(bind), cl.indices[s].base, cl.indices[s].span);
						note_binding_files(BINDING_VECTOR_NAME(bind), slot_bind);
					}
					tree stype = MAYBE_STAT_TYPE(slot_bind);
					if (stype && DECL_P(stype) && in_main_file(DECL_SOURCE_LOCATION(stype))) {
						process_decl(stype);
						walk_template_bodies(stype);
					}
					for (ovl_iterator it(MAYBE_STAT_DECL(slot_bind)); it; ++it) {
						tree d = *it;
						if (d && DECL_P(d) && in_main_file(DECL_SOURCE_LOCATION(d))) {
							process_decl(d);
							walk_template_bodies(d);
						}
					}
				}
			}
		}
	}
}

static void on_finish_decl(void *gcc_data, void *) {
	tree d = (tree)gcc_data;
	if (!d) return;
	if (TREE_CODE(d) == TEMPLATE_DECL) {
		tree r = DECL_TEMPLATE_RESULT(d);
		if (r && (TREE_CODE(r) == FUNCTION_DECL || TREE_CODE(r) == VAR_DECL || TREE_CODE(r) == TYPE_DECL)) {
			record_lexical_namespace(r);
			emit_template_params(d);
			scan_declaration_type_qualifiers(r, d);
			if (TREE_CODE(r) == TYPE_DECL && TREE_TYPE(r) && TREE_CODE(TREE_TYPE(r)) == TYPENAME_TYPE) {
				emit_type_name_at(DECL_SOURCE_LOCATION(r), TREE_TYPE(r));
			}
		}
		return;
	}
	if (TREE_CODE(d) != FUNCTION_DECL && TREE_CODE(d) != VAR_DECL) return;
	tree ctx = DECL_CONTEXT(d);
	if (!ctx || (TREE_CODE(ctx) != NAMESPACE_DECL && !TYPE_P(ctx))) return;
	record_lexical_namespace(d);
	scan_declaration_type_qualifiers(d);
	if (TREE_CODE(d) == VAR_DECL) maybe_emit_deducible_decl_targs(d, DECL_INITIAL(d));
	if (TREE_CODE(ctx) != NAMESPACE_DECL) return;
	tree id = DECL_NAME(d);
	if (!id || TREE_CODE(id) != IDENTIFIER_NODE) return;
	if (IDENTIFIER_LENGTH(id) >= 1 && IDENTIFIER_POINTER(id)[0] == '_') return;
	emit_decl(d, DECL_SOURCE_LOCATION(d));
	walk_fn_default_args(d);
	emit_fn_params(d);
	emit_sym(d);
}

static void on_finish_parse_function(void *gcc_data, void *) {
	tree fndecl = (tree)gcc_data;
	record_lexical_namespace(fndecl);
	if (!fndecl || TREE_CODE(fndecl) != FUNCTION_DECL) {
		return;
	}
	tree ctx = DECL_CONTEXT(fndecl);
	if (!ctx || !TYPE_P(ctx)) {
		return;
	}
	tree owner = TYPE_NAME(ctx);
	if (owner && DECL_P(owner) && in_main_file(DECL_SOURCE_LOCATION(owner))) {
		return;
	}
	scan_declaration_type_qualifiers(fndecl);
}

static void on_finish_type(void *gcc_data, void *) {
	tree type = (tree)gcc_data;
	if (!type || !TYPE_P(type) || LAMBDA_TYPE_P(type)) return;
	tree name = TYPE_NAME(type);
	if (!name || TREE_CODE(name) != TYPE_DECL || !in_main_file(DECL_SOURCE_LOCATION(name))) return;
	emit_sym(name);
	emit_type(name);
	emit_type_members(type);
}

static int g_complete_scopes = 0;
static auto_vec<tree> *g_complete_queue = nullptr;
static auto_vec<int> *g_complete_depths = nullptr;
static hash_set<tree> *g_complete_seen = nullptr;
static constexpr int complete_type_depth = 3;
static constexpr unsigned complete_type_cap = 2000;

static tree complete_strip(tree type, int *indirection) {
	*indirection = 0;
	for (int guard = 0; type && guard < 16; ++guard) {
		if (TREE_CODE(type) == REFERENCE_TYPE) {
			type = TREE_TYPE(type);
		}
		else if (TREE_CODE(type) == POINTER_TYPE) {
			++*indirection;
			type = TREE_TYPE(type);
		}
		else {
			break;
		}
	}
	return type && TYPE_P(type) ? TYPE_MAIN_VARIANT(type) : NULL_TREE;
}

static bool complete_reserved_name(const char *name) {
	return name[0] == '_' && (name[1] == '_' || (name[1] >= 'A' && name[1] <= 'Z'));
}

static void complete_enqueue(tree type, int depth) {
	if (!type || depth > complete_type_depth || g_complete_queue->length() >= complete_type_cap) return;
	if (!RECORD_OR_UNION_TYPE_P(type) && TREE_CODE(type) != ENUMERAL_TYPE) return;
	if (LAMBDA_TYPE_P(type) || g_complete_seen->add(type)) return;
	g_complete_queue->safe_push(type);
	g_complete_depths->safe_push(depth);
}

static void complete_out_type(tree type, int depth) {
	int indirection = 0;
	tree stripped = complete_strip(type, &indirection);
	if (stripped) {
		out_str_sanitized(type_as_string(stripped, TFF_SCOPE));
	}
	out_char('\t');
	out_int(indirection);
	out_char('\t');
	if (type && TYPE_P(type)) {
		out_str_sanitized(type_as_string(type, TFF_SCOPE));
	}
	complete_enqueue(stripped, depth);
}

static void complete_out_params(tree fn) {
	bool first = true;
	for (tree p = DECL_ARGUMENTS(fn); p; p = DECL_CHAIN(p)) {
		if (DECL_ARTIFICIAL(p) || is_this_parameter(p)) continue;
		if (!first) out_char('\x1f');
		first = false;
		if (TREE_TYPE(p)) out_str_sanitized(type_as_string(TREE_TYPE(p), TFF_SCOPE));
		out_char('\x1e');
		if (DECL_NAME(p)) out_str(IDENTIFIER_POINTER(DECL_NAME(p)));
	}
}

static tree complete_function_of(tree decl) {
	if (decl && TREE_CODE(decl) == TEMPLATE_DECL) decl = DECL_TEMPLATE_RESULT(decl);
	return decl && TREE_CODE(decl) == FUNCTION_DECL ? decl : NULL_TREE;
}

static const char *complete_kind(tree decl, bool member) {
	if (complete_function_of(decl)) return member ? "method" : "function";
	switch (TREE_CODE(decl)) {
		case PARM_DECL: return "parameter";
		case FIELD_DECL: return "field";
		case VAR_DECL: return member ? "field" : "variable";
		case CONST_DECL: return "enumerator";
		case NAMESPACE_DECL: return "name_space";
		case TYPE_DECL: return "type";
		default: return nullptr;
	}
}

static void complete_out_entity(tree decl, int depth) {
	if (tree fn = complete_function_of(decl)) {
		complete_out_type(TREE_TYPE(TREE_TYPE(fn)), depth);
		out_char('\t');
		complete_out_params(fn);
		return;
	}
	if (TREE_CODE(decl) == NAMESPACE_DECL) {
		out_str("\t0\t\t");
		return;
	}
	complete_out_type(TREE_TYPE(decl), depth);
	out_char('\t');
}

static void complete_member(tree type, tree member, int depth) {
	const char *kind = complete_kind(member, true);
	if (!kind) return;
	tree fn = complete_function_of(member);
	const char *name = nullptr;
	if (fn && DECL_CONSTRUCTOR_P(fn)) {
		if (DECL_ARTIFICIAL(fn) || !TYPE_IDENTIFIER(type)) return;
		name = IDENTIFIER_POINTER(TYPE_IDENTIFIER(type));
	}
	else {
		if (DECL_ARTIFICIAL(member) && TREE_CODE(member) != TYPE_DECL) return;
		if (TREE_CODE(member) == TYPE_DECL && DECL_SELF_REFERENCE_P(member)) return;
		if (fn && (DECL_MAYBE_IN_CHARGE_DESTRUCTOR_P(fn) || DECL_CONV_FN_P(fn) || DECL_CLONED_FUNCTION_P(fn))) return;
		tree id = DECL_NAME(member);
		if (!id || TREE_CODE(id) != IDENTIFIER_NODE) return;
		name = IDENTIFIER_POINTER(id);
	}
	if (!name || !*name || complete_reserved_name(name)) return;

	out_str("GSECMEMBER\t");
	out_str_sanitized(type_as_string(type, TFF_SCOPE));
	out_char('\t');
	out_str(name);
	out_char('\t');
	out_str(kind);
	out_char('\t');
	const bool is_static = fn ? !DECL_OBJECT_MEMBER_FUNCTION_P(fn) : TREE_CODE(member) == VAR_DECL || TREE_CODE(member) == CONST_DECL;
	if (is_static) out_char('s');
	if (fn && DECL_IOBJ_MEMBER_FUNCTION_P(fn) && DECL_CONST_MEMFUNC_P(fn)) out_char('c');
	if (TREE_PROTECTED(member)) out_char('r');
	if (TREE_PRIVATE(member)) out_char('p');
	out_char('\t');
	complete_out_entity(member, depth + 1);
	out_char('\n');
}

static void complete_type_entry(tree type, int depth) {
	if (!COMPLETE_TYPE_P(type)) return;
	out_str("GSECTYPE\t");
	out_str_sanitized(type_as_string(type, TFF_SCOPE));
	out_char('\n');
	if (TREE_CODE(type) == ENUMERAL_TYPE) {
		for (tree v = TYPE_VALUES(type); v; v = TREE_CHAIN(v)) {
			tree cst = TREE_VALUE(v);
			if (cst && TREE_CODE(cst) == CONST_DECL) complete_member(type, cst, depth);
		}
		return;
	}
	if (tree binfo = TYPE_BINFO(type)) {
		for (int i = 0; i < (int)BINFO_N_BASE_BINFOS(binfo); ++i) {
			tree base = TYPE_MAIN_VARIANT(BINFO_TYPE(BINFO_BASE_BINFO(binfo, i)));
			out_str("GSECBASE\t");
			out_str_sanitized(type_as_string(type, TFF_SCOPE));
			out_char('\t');
			out_str_sanitized(type_as_string(base, TFF_SCOPE));
			out_char('\n');
			complete_enqueue(base, depth);
		}
	}
	for (tree f = TYPE_FIELDS(type); f; f = DECL_CHAIN(f)) {
		complete_member(type, f, depth);
	}
}

static void complete_drain_types() {
	for (unsigned i = 0; i < g_complete_queue->length(); ++i) {
		complete_type_entry((*g_complete_queue)[i], (*g_complete_depths)[i]);
	}
}

static void complete_scope(int id, int parent, const char *kind, int open, int close) {
	const source_token &from = (*g_source_tokens)[open];
	const source_token &to = (*g_source_tokens)[close];
	out_printf("GSECSCOPE\t%d\t%d\t%s\t%d\t%d\t%d\t%d\t", id, parent, kind, (int)from.line, (int)from.byte_column, (int)to.line, (int)to.byte_column);
}

static void complete_decl(int scope, tree decl) {
	if (!decl || !DECL_P(decl) || DECL_ARTIFICIAL(decl) || is_this_parameter(decl)) return;
	const char *kind = complete_kind(decl, false);
	tree id = DECL_NAME(decl);
	expanded_location xl;
	if (!kind || !id || TREE_CODE(id) != IDENTIFIER_NODE || !expand_main(DECL_SOURCE_LOCATION(decl), &xl)) return;
	out_printf("GSECDECL\t%d\t%s\t%s\t%d\t%d\t", scope, IDENTIFIER_POINTER(id), kind, xl.line, xl.column);
	complete_out_entity(decl, 0);
	out_char('\n');
}

static tree complete_bind_cb(tree *tp, int *walk_subtrees, void *data) {
	tree t = *tp;
	if (TREE_CODE(t) == LAMBDA_EXPR) {
		*walk_subtrees = 0;
		return NULL_TREE;
	}
	if (TREE_CODE(t) != BIND_EXPR) return NULL_TREE;
	*walk_subtrees = 0;
	int scope = *(int *)data;
	const int closing = source_token_at(EXPR_LOCATION(t), source_token_kind::right_brace);
	const int opening = closing >= 0 ? (*g_source_tokens)[closing].pair : -1;
	if (opening >= 0 && opening < closing) {
		const int parent = scope;
		scope = g_complete_scopes++;
		complete_scope(scope, parent, "block", opening, closing);
		out_str("\t\t0\t\n");
	}
	for (tree decl = BIND_EXPR_VARS(t); decl; decl = DECL_CHAIN(decl)) {
		complete_decl(scope, decl);
	}
	tree body = BIND_EXPR_BODY(t);
	if (body) walk_tree_without_duplicates(&body, complete_bind_cb, &scope);
	return NULL_TREE;
}

static void complete_function(tree fndecl, tree body) {
	int open = -1;
	int close = -1;
	if (!g_complete || !body || !function_body_braces(fndecl, &open, &close)) return;
	int id = g_complete_scopes++;
	complete_scope(id, 0, "function", open, close);
	tree owner = DECL_CONTEXT(fndecl);
	if (owner && TYPE_P(owner) && !LAMBDA_TYPE_P(owner)) {
		out_str_sanitized(type_as_string(TYPE_MAIN_VARIANT(owner), TFF_SCOPE));
		complete_enqueue(TYPE_MAIN_VARIANT(owner), 0);
	}
	out_char('\t');
	complete_out_type(TREE_TYPE(TREE_TYPE(fndecl)), 0);
	out_char('\n');
	for (tree ns = enclosing_namespace(fndecl); ns && TREE_CODE(ns) == NAMESPACE_DECL && ns != global_namespace; ns = DECL_CONTEXT(ns)) {
		out_printf("GSECUSING\t%d\t", id);
		print_ns_qualified(ns);
		out_char('\n');
	}
	for (tree p = DECL_ARGUMENTS(fndecl); p; p = DECL_CHAIN(p)) {
		complete_decl(id, p);
	}
	walk_tree_without_duplicates(&body, complete_bind_cb, &id);
}

static void complete_namespace(tree ns, hash_set<tree> &visited) {
	if (visited.add(ns)) return;
	cp_binding_level *lvl = NAMESPACE_LEVEL(ns);
	if (!lvl) return;
	for (tree d = lvl->names; d; d = DECL_CHAIN(d)) {
		if (!DECL_P(d)) continue;
		const bool nested = TREE_CODE(d) == NAMESPACE_DECL && d != ns && !DECL_NAMESPACE_ALIAS(d);
		if (in_main_file(DECL_SOURCE_LOCATION(d))) {
			const char *kind = complete_kind(d, false);
			tree id = DECL_NAME(d);
			const bool named = kind && id && TREE_CODE(id) == IDENTIFIER_NODE && !complete_reserved_name(IDENTIFIER_POINTER(id));
			const bool self_reference = TREE_CODE(d) == TYPE_DECL && DECL_SELF_REFERENCE_P(d);
			if (named && !self_reference && (TREE_CODE(d) != NAMESPACE_DECL || nested)) {
				out_str("GSECNS\t");
				print_ns_qualified(ns);
				out_printf("\t%s\t%s\t", IDENTIFIER_POINTER(id), kind);
				complete_out_entity(d, 0);
				out_char('\n');
			}
		}
		if (nested) complete_namespace(d, visited);
	}
}

static void on_finish(void *, void *) {
	emit_directive_names();
	emit_attribute_names();
	emit_identifier_inventory();
	scan_template_prototypes();
	emit_static_assert_names();
	walk_ns(global_namespace);
	emit_unused_locals();
	emit_unused_imports();
	if (g_complete) {
		hash_set<tree> visited;
		complete_namespace(global_namespace, visited);
		complete_drain_types();
	}
	if (g_out) {
		out_str("GSEDONE\n");
	}
	out_flush();
	if (g_out) {
		fflush(g_out);
	}
}


int plugin_init(struct plugin_name_args *info, struct plugin_gcc_version *version) {
	if (!plugin_default_version_check(version, &gcc_version)) return 1;
	g_walked = new hash_set<tree>();
	g_visited_ns = new hash_set<tree>();
	g_emitted = new hash_set<tree>();
	g_emitted_defs = new hash_set<tree>();
	g_name_sweep = new hash_map<tree, auto_vec<tree> *>();
	g_name_precise = new hash_map<tree, auto_vec<tree> *>();
	g_name_local = new hash_set<tree>();
	g_name_files = new hash_map<tree, auto_vec<tree> *>();
	for (int i = 0; i < info->argc; ++i) {
		if (info->argv[i].key && strcmp(info->argv[i].key, "out") == 0 && info->argv[i].value) {
			g_out = fopen(info->argv[i].value, "w");
		}
		if (info->argv[i].key && strcmp(info->argv[i].key, "root") == 0 && info->argv[i].value && g_root_count < 8) {
			g_roots[g_root_count] = xstrdup(info->argv[i].value);
			g_root_lens[g_root_count] = strlen(g_roots[g_root_count]);
			++g_root_count;
		}
		if (info->argv[i].key && strcmp(info->argv[i].key, "index") == 0) {
			g_index_only = true;
		}
		if (info->argv[i].key && strcmp(info->argv[i].key, "audit") == 0) {
			g_audit = true;
		}
		if (info->argv[i].key && strcmp(info->argv[i].key, "complete") == 0) {
			g_complete = true;
		}
	}
	if (g_complete) {
		g_complete_queue = new auto_vec<tree>();
		g_complete_depths = new auto_vec<int>();
		g_complete_seen = new hash_set<tree>();
		out_str("GSECSCOPE\t0\t-1\tname_space\t1\t1\t2147483647\t1\t\t\t0\t\n");
		g_complete_scopes = 1;
	}
	atexit(out_flush);
	register_callback(info->base_name, PLUGIN_PRE_GENERICIZE, on_pre_genericize, nullptr);
	register_callback(info->base_name, PLUGIN_FINISH_PARSE_FUNCTION, on_finish_parse_function, nullptr);
	register_callback(info->base_name, PLUGIN_FINISH_DECL, on_finish_decl, nullptr);
	register_callback(info->base_name, PLUGIN_FINISH_TYPE, on_finish_type, nullptr);
	register_callback(info->base_name, PLUGIN_FINISH, on_finish, nullptr);
	return 0;
}
