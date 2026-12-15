# GSE Style Guide

Layout conventions in this codebase: tabs, brace style, pointer alignment, how to indent continuations, where blank lines go inside namespaces, no vertical alignment, always-braces on `if`/`for`/`while`, "fully wrapped or fully inline" arg lists (never bin-packed). The formatter enforces the layout against a 100-column limit; see [Formatting](#formatting) for every rule it applies. Beyond layout, this document covers the semantic conventions — naming, API shape, and patterns specific to the engine.

## Naming
- STL style (snake_case for everything).
- snake_case includes compile-time constants, `static constexpr`, enum values, and `shader_constant_block` fields. There is no `SCREAMING_SNAKE_CASE` in this codebase — the HLSL/C habit of uppercase constants does not carry over.
- Private member variables prefixed with `m_`.
- Do not prefix functions with `get_`. The verb is implied — a function that returns a value is already a getter. Use the noun (`name()`, `value()`), `_of` for projections (`type_of(x)`, `annotation_of<A>(m)`), or a verb that describes the action (`fetch_`, `compute_`, `find_`) when the work is non-trivial.

## Comments

Do not add comments. Code should be self-documenting.

---

## Bodies on Their Own Line

A body goes on its own line even when it holds a single statement — never collapse it. This holds for `if`/`for`/`while`, non-empty lambdas, and `struct`/`class`/`union` bodies alike — a one-line record body must still be expanded. Keep it expanded:

```cpp
// correct
struct binding {
    using element = T;
};

// wrong
struct binding { using element = T; };
```

Empty bodies stay collapsed (`{}`, `= default`).

---

## Annotations

A class head keeps its annotations on the head line when the whole head fits in 100 columns, and otherwise breaks after the last annotation, with the name, bases and `{` on the next line. An enumerator's annotation trails it. Never pad with spaces to align entities past their annotations:

```cpp
// correct
struct [[= system_state<"Agent">{}]] data {
	...
};

enum class agent_state : std::uint8_t {
	idle [[= state_style{
		.label = "idle",
		.color = &gui::style::color_text_secondary,
	}]],
	working [[= state_style{
		.label = "working",
		.color = &gui::style::color_accent,
	}]],
};

// wrong — alignment padding after the annotation
enum class cull : std::uint8_t {
	[[= vk::CullModeFlagBits::eNone]]   none,
};
```

Design the annotation to fit the `gse.meta` helpers: one concrete aggregate per enum, with fixed-size `char` arrays for text, so `annotation_from_enum` can find it. Accessors return the aggregate by value, so bind it to a named local before taking a `std::string_view` into one of its arrays — a view into a returned temporary dangles.

---

## New Code in Non-Compliant Files

Many files predate a rule here. Write new and edited code to this guide even when the surrounding file violates it; "it matches the existing style" is not a defense for a new violation. Do not restyle the untouched parts of the file to compensate — a change should contain only its own subject.

---

## Function Declarations and Definitions

**Declarations** go inside the namespace; **definitions** go outside it:

```cpp
export namespace gse::foo {
    auto bar(
        const type& param1,
        type param2
    ) -> return_type;
}

auto gse::foo::bar(const type& param1, type param2) -> return_type {
    ...
}
```

- Declarations with parameters always wrap: one parameter per line and `)` on its own line.
- Definitions never wrap their parameter list.
- Zero-parameter declarations remain inline as `()`.
- Put one blank line between adjacent function declarations.
- This applies to constructors, operators, static functions, and templates.

When an inline member definition is moved out of an exported type, keep the out-of-class definition's parameter list on one line:

```cpp
struct value {
    auto find(
        std::string_view key
    ) const -> const value*;
};

auto value::find(const std::string_view key) const -> const value* {
    ...
}
```

Default argument values belong only on declarations, never on definitions.

There is one legitimate in-namespace definition: a `consteval` helper whose result is consumed by a `using` alias in the same file (e.g. `using foo = [: substitute(^^variant, define_static_array(helper())) :];`). The language requires the definition to be visible where the alias is parsed, and the alias must live in the export namespace block, so the helper is defined there too. Do not split this case; nothing else qualifies.

When a constructor has an initializer list, keep it on the same line as the signature with `{` following immediately. If the body is empty, collapse to `{}`:

```cpp
my_type::my_type(const foo& f) : m_foo(f) {}

my_type::my_type(const foo& f, const bar& b) : m_foo(f), m_bar(b) {
    do_something();
}
```

Prefer `non_copyable` / `non_movable` base classes over writing deleted copy/move declarations by hand. Always declare a destructor in the derived class to suppress virtual destructor warnings from the base. **A user-declared destructor implicitly deletes the move operations**, so when inheriting from `non_copyable` you must also re-declare the move ops as defaulted, otherwise the type silently becomes immovable and standard containers (`std::vector`, `std::pair`, etc.) will refuse to hold it:

```cpp
// correct
class my_type : public non_copyable {
public:
    ~my_type();

    my_type(
        my_type&&
    ) noexcept = default;

    auto operator=(
        my_type&&
    ) noexcept -> my_type& = default;
};

// wrong — user-declared destructor kills the implicit move ops; instances
// can't be stored in vector or moved out of pair
class my_type : public non_copyable {
public:
    ~my_type();
};

// wrong — re-implementing what non_copyable already provides
class my_type {
public:
    my_type(
        const my_type&
    ) = delete;

    auto operator=(
        const my_type&
    ) -> my_type& = delete;
};
```

Long `if` conditions are not wrapped — keep them on one line even if they exceed the column limit.

---

## File Organization

Each file should have one `export namespace` block containing all declarations, followed by all definitions outside it. Never reopen or add a second `export namespace` block to interleave declarations and definitions.

When a file contains multiple sizeable class definitions, give each sizeable class its own file. Small related types (e.g. a group of phase structs, or a handful of POD structs) can share a file. A class is "sizeable" if its definition section would be long enough to make you scroll past other class declarations to reach it.

---

## Module Visibility

Do not use `detail` namespaces or anonymous namespaces to hide implementation. In C++ modules, anything not in an `export` block is already module-private. Use a plain non-exported namespace block instead:

```cpp
// correct — module-private, no leakage, no noise
namespace gse {
    struct my_impl_helper { ... };
}

// wrong — detail namespace is unnecessary ceremony
namespace gse::detail {
    struct my_impl_helper { ... };
}

// wrong — anonymous namespace is unnecessary in modules
namespace {
    struct my_impl_helper { ... };
}
```

The same holds for `static` on a namespace-scope function. It is the C spelling of an anonymous namespace and it is redundant for the same reason — a non-exported function already has module linkage. Module-private *functions* are declared in the same non-exported namespace block as the module-private types, and defined out-of-namespace, exactly like exported ones:

```cpp
// correct — declared with the other module-private entities, defined below
namespace gse {
    auto my_impl_helper(
        int value
    ) -> void;
}

auto gse::my_impl_helper(const int value) -> void { ... }

// wrong — C-style file-scope hiding
static auto my_impl_helper(const int value) -> void { ... }
```

Besides matching the exported style, this frees a definition from having to sit above its callers — a `static` helper is load-bearing on definition order, a declared one is not. The `static` spelling is also the one with no automated check behind it, so it is how the habit gets back in; catch it in review.

This is not a module-only rule. It holds in every translation unit, including non-module `.cpp` files and single-TU executables (e.g. the codegen tools) — TU-local helpers go at file scope or in a named namespace, never an anonymous one.

---

## `inline` on Functions

Do not mark functions `inline` in module interface or implementation units. In modules, function definitions attached to the module have implicit module linkage — ODR is handled per-module, not via the `inline` mechanism the preprocessor header model needed. Writing `inline` is redundant and signals "I don't know why this is here."

```cpp
// correct
auto simd_cpu_supported() noexcept -> bool {
    return sse2;
}

// wrong — inline is meaningless here
inline auto simd_cpu_supported() noexcept -> bool {
    return sse2;
}
```

The only legitimate use of `inline` inside a module is `inline namespace` (for versioning), which is a different feature sharing the keyword.

**Non-`constexpr` namespace-scope variables are different.** A non-`inline` namespace-scope variable in a module interface (especially `thread_local` ones) gets emitted by every TU that imports the module, producing duplicate-symbol errors at link time. Mark these `inline` — `inline thread_local foo bar;` for TLS, `inline foo bar;` for plain globals. This is the variable-deduplication mechanism, not the function-linkage one — different semantics, same keyword.

```cpp
// correct — single definition shared across importers
inline thread_local thread_buffer tls;
inline std::atomic<bool> trace_enabled = true;

// wrong — every TU that imports this module emits its own copy
thread_local thread_buffer tls;
std::atomic<bool> trace_enabled = true;
```

**`constexpr` variables don't need `inline`.** Since C++17, namespace-scope `constexpr` variables are implicitly `inline`. Writing `inline constexpr` is redundant — plain `constexpr` is the form.

```cpp
// correct
constexpr std::array<std::string_view, 5> exts = { ".png", ".jpg", ".jpeg", ".tga", ".bmp" };

// wrong — inline is implied by constexpr at namespace scope
inline constexpr std::array<std::string_view, 5> exts = { ".png", ".jpg", ".jpeg", ".tga", ".bmp" };
```

---

## Concepts in Template Parameter Lists

When constraining a template parameter on a single concept, put the concept in place of `typename`. Do not write a separate `requires` clause for that constraint:

```cpp
// correct — concept is the parameter introducer
template <has_asset_format T>
auto load_baked(
    const std::filesystem::path& path,
    T& out
) -> bool;

// wrong — extra requires clause for what is just a single concept
template <typename T> requires has_asset_format<T>
auto load_baked(
    const std::filesystem::path& path,
    T& out
) -> bool;
```

Reserve `requires` clauses for constraints that genuinely don't fit the parameter slot — multi-parameter relationships, ad-hoc `requires { ... }` expressions, or boolean compositions of concepts.

```cpp
// correct — relationship between two parameters needs a requires clause
template <typename T, typename U> requires std::convertible_to<T, U>
auto coerce(
    T&& v
) -> U;
```

Apply the same rule to abbreviated function templates (`auto` parameters) — use the concept directly:

```cpp
// correct
auto print_one(
    std::integral auto v
) -> void;

// wrong
auto print_one(
    auto v
) -> void requires std::integral<decltype(v)>;
```

---

## Namespace Qualifiers

Strip all redundant namespace qualifiers. If a name is already visible in the current scope, do not qualify it:

```cpp
// correct — inside gse::foo context, bar_type is already visible
auto gse::foo::do_thing(const bar_type& x) -> result_type {
    ...
}

// wrong — gse::foo:: prefix is redundant here
auto gse::foo::do_thing(const gse::foo::bar_type& x) -> gse::foo::result_type {
    ...
}
```

This applies to both function signatures and bodies.

---

## Aggregate Initialization

When the type is already known from the assignment target, omit the explicit type name from the brace initializer:

```cpp
// correct — map value type is already known
ctrl.parameters[key] = {
    .value = value,
    .is_trigger = false,
};

// wrong — animation_parameter is redundant
ctrl.parameters[key] = animation_parameter{
    .value = value,
    .is_trigger = false,
};
```

For function call arguments where the type is needed for template deduction, keep the explicit type.

Designated initializers go inline `{ .a = x, .b = y }` when the whole list fits within 100 columns and has no nested multi-line braces; otherwise one `.member = value,` per line with a trailing comma and `}` at the opener's indent.

---

## Type-Safe Units (`gse.math`)

Always use the unit system for physical quantities. Never represent them with raw `float`, `double`, or integer types. This applies everywhere — member variables, function parameters, return types, local variables.

### Available quantity types

| Quantity | Type alias | Unit constants |
|---|---|---|
| Time | `time` | `nanoseconds`, `microseconds`, `milliseconds`, `seconds`, `minutes`, `hours` |
| Length / distance | `length` | `meters`, `centimeters`, `millimeters`, `kilometers`, `feet`, `inches`, `yards` |
| Displacement (relative) | `displacement` | same as length |
| Position (absolute) | `position` | same as length |
| Angle | `angle` | `radians`, `degrees` |
| Mass | `mass` | `kilograms`, `grams`, `pounds` |
| Velocity | `velocity` | `meters_per_second`, `kilometers_per_hour`, `miles_per_hour` |
| Acceleration | `acceleration` | `meters_per_second_squared` |
| Angular velocity | `angular_velocity` | `radians_per_second`, `degrees_per_second` |
| Force | `force` | `newtons`, `pounds_force` |
| Torque | `torque` | `newton_meters` |
| Energy | `energy` | `joules`, `kilojoules`, `megajoules` |
| Power | `power` | `watts`, `kilowatts` |
| Mass | `mass` | `kilograms`, `grams` |
| Inverse mass | `inverse_mass` | `per_kilograms` |
| Inertia | `inertia` | `kilograms_meters_squared` |
| Stiffness | `stiffness` | `newtons_per_meter` |
| Density | `density` | `kilograms_per_cubic_meter` |
| Area | `area` | `square_meters` |
| Percentage | `percentage<T>` | — |

Construct values using the unit constant as a callable:

```cpp
// correct
const time timeout = seconds(5.f);
const length jump_height = meters(1.2f);
const angle fov = degrees(90.f);
const velocity max_speed = meters_per_second(10.f);

// wrong — raw floats with no unit
const float timeout = 5.f;
const float jump_height = 1.2f;
const float fov = 90.f;
```

Numeric type can be specified via `time_t<T>`, `length_t<T>`, etc. when `float` is not appropriate (e.g. `time_t<std::uint32_t>`).

Unit types are layout-compatible with their underlying arithmetic type and pass through math and GPU push constants directly. `.as<Unit>()` is the only exit to a raw scalar and it always names the unit (e.g. `time.as<milliseconds>()` from ns-stored time, `timeout.as<nanoseconds>()` for a driver call). There is no conversion operator: `static_cast<float>(q)` does not compile, so every strip is greppable and states its unit. Wire and file structs carry the quantity type itself; do not flatten to `float` at a message boundary.

### Stay in the Unit Type

`.as<Unit>()` is an exit from the type system, not a way to "get a number to do maths with". Naming a unit does not make an expression dimensionally careful — converting early and then doing `double` arithmetic is exactly the weakly-typed math the unit system exists to prevent. It has **one** legitimate purpose: an external contract that mandates a specific unit (a wire/file format, an OS or driver API, a shader constant). Everything else stays in the quantity.

The three cases that tempt a conversion, and what to write instead:

```cpp
// wrong — converts, then divides two raw doubles
const double ratio = span.as<milliseconds>() / peak.as<milliseconds>();
// correct — same-dimension division is ALREADY dimensionless
const double ratio = span / peak;

// wrong — converts to compare against a bare number
if (duration.as<microseconds>() < 5.0) { ... }
// correct — quantities are ordered; the threshold carries its own unit
const time min_span = microseconds(5.0);
if (duration < min_span) { ... }

// wrong — converts to scale by a count
const double per_column = total.as<microseconds>() / columns;
// correct — quantity / scalar is a quantity
const time per_column = total / static_cast<double>(columns);
```

`std::max`, `std::clamp`, and every comparison work on quantities directly. A ratio of two same-dimension quantities is a plain `double` by construction, so the units cancel whether or not you convert first — converting only throws away the checking. If a `.as<>()` result flows into arithmetic with anything else derived from a quantity, it is wrong.

Function-local `const` is the right home for a unit-typed threshold. Do not introduce one as a `constexpr` at module namespace scope — that serialises a reflection-derived NTTP into the BMI and corrupts it.

---

## Deducing `this`

Use abbreviated explicit object parameters (deducing `this`) to collapse const/non-const overload pairs into a single function. Do not introduce a named `Self` template parameter when `this auto& self` expresses the constraint:

```cpp
// correct — one function handles both const and non-const
auto networked_data(
	this auto& self
) -> decltype(auto);

// wrong — two identical functions differing only in constness
auto networked_data() -> network_data_t&;

auto networked_data() const -> const network_data_t&;
```

Collapsing that pair is the use case, not "use deducing `this` everywhere". When only one access mode is actually needed, name the class and the concrete return type instead — a deduced object parameter claims the function serves const callers, and if none exist the claim is false:

```cpp
// correct — every caller is non-const, so say so
auto render_queue_entries(
	this model_instance& self
) -> std::span<render_queue_entry>;

// wrong — deduced for a constness nobody asks for
template <typename Self>
auto render_queue_entries(
	this Self& self
) -> decltype(auto);
```

Virtual functions cannot use deducing `this` — keep those as regular const/non-const overloads if needed.

---

## Mutation and `mutable`

Do not use `mutable` to work around `const` on system state or engine objects. Another system's state is read-only by design (`shared_view<X>`); if something needs to be mutated, push a channel request and let the owning system apply the write in its own `run()`. `mutable` hides the mutation from the type system and bypasses the engine's ownership and scheduling guarantees.

```cpp
// correct — request the write through the owning system's channel
ctx.channels.push<set_some_field_request>({
    .value = value,
});

// wrong — punches a hole in const to sneak in a write
mutable int m_some_field = 0;  // in a system state accessed via shared_view
```

---

## Published Ownership

Use `[[= stable_shared]]` for a shared `unique_ptr` only when the pointee is initialized once and its address remains stable until system shutdown. The shared-view infrastructure rejects a `unique_ptr` annotated with ordinary `shared` and asserts if a stable shared pointer is reseated after publication.

Represent replaceable published generations with `shared_ptr<const T>`. The `const` makes each generation immutable and the shared ownership keeps an older generation alive while consumers finish using it. For independently scheduled producer and consumer systems, publish the owning snapshot through a channel and let each consumer retain the latest generation.

Never capture a raw pointer or reference from a shared view in a deferred callback or task unless it comes from a stable shared owner. Capture an owning immutable snapshot instead.

---

## Channel Pushes

Pass the message type to `channels.push` as an explicit template argument; do not let it deduce from the argument. The type is the identity of the event — keep it visible at the call site:

```cpp
// correct — reads as "publish a play_request"
ctx.channels.push<play_request>({
    .clip = clip,
    .loop = true,
});

// wrong — the event type hides inside a constructor expression
ctx.channels.push(play_request{ .clip = clip, .loop = true });
ctx.channels.push(std::move(req));
```

For an existing variable, write `channels.push<decltype(req)>(std::move(req))`, or rebuild a fresh aggregate at the push site.

---

## Formatters

Math and engine types ship `std::formatter` specializations — `vec`, `quat`, `mat`, `rect_t`, `quantity` (so every unit type), and `id`. Enums are formattable too, through a reflection-based global formatter in `gse.meta`. Pass the whole value with a single format spec; do not decompose into components or hand-write a switch-based label helper:

```cpp
// correct — the element spec forwards to each component's quantity formatter
gse::log::println("pos={:.2f}", drum_local);   // pos=(2.50 m, 3.20 m, 6.10 m)

// wrong — decomposing what the formatter already handles
gse::log::println("pos=({:.2f}, {:.2f}, {:.2f})", drum_local.x(), drum_local.y(), drum_local.z());
```

Inline per-component labels (`x`/`y`/`z`) are the only reason to decompose — the exception, not the default.

For quantities the format spec is `{[value-spec]:[unit]}` — everything before the inner `:` goes to the underlying arithmetic formatter, and the trailing token picks the unit. It **converts and appends the unit name**, so it replaces the conversion, the precision, and the unit label in one spec:

```cpp
// correct
std::format("{:.2f:us}", per_frame);   // 1234.56 us

// wrong — hand-rolled conversion and precision
format_fixed(per_frame.as<microseconds>(), buffer);

// wrong — unit baked into the surrounding text instead of the value
std::format("{:.2f} us per column", total.as<microseconds>() / columns);
draw_stat(ctx, rect, y, "peak us", value);
```

A unit that appears in a format literal, a column heading, or a label string is the tell that the value was converted by hand. Column widths must account for the appended unit — the profile dump pairs a `{:>10.2f:us}` value with a `{:>13}` heading for exactly that reason.

---

## Returning Contiguous Sequences

When a getter exposes a contiguous sequence (vector, array, etc.) that callers only need to iterate or index, return `std::span<const T>` rather than `const std::vector<T>&` (or any other concrete container reference). The span gives callers the same iteration / indexing surface, decouples them from the storage choice, and lets the implementation switch between `std::vector`, `std::array`, a fixed buffer, etc. without breaking the public API.

```cpp
// correct
[[nodiscard]] auto formats() const -> std::span<const vk::SurfaceFormatKHR>;

// wrong — locks the API to a specific container
[[nodiscard]] auto formats() const -> const std::vector<vk::SurfaceFormatKHR>&;
```

Use a concrete container reference only when the caller genuinely needs container-specific operations (e.g. `.reserve()`, `.emplace_back()`, `.size()` returning the container's exact size_type) — and consider whether the API should expose those at all. If the caller just iterates or indexes, return a span.

---

## Ranges and Views

Prefer `std::ranges` algorithms over raw loops where applicable. Use `std::views` (e.g. `std::views::keys`, `std::views::values`) when iterating over only the keys or values of a map instead of iterating the full pair:

```cpp
// correct
for (const auto& key : std::views::keys(my_map)) { ... }
for (const auto& val : std::views::values(my_map)) { ... }

// wrong
for (const auto& [key, val] : my_map) {
    (void)val;
    use(key);
}
```

Prefer `std::ranges::` algorithm versions over `std::` versions:

```cpp
// correct
std::ranges::find(container, value);
std::ranges::sort(container);

// wrong
std::find(container.begin(), container.end(), value);
std::sort(container.begin(), container.end());
```

---

## Structured Bindings

Use structured bindings whenever decomposing a pair, tuple, or aggregate — especially in range-for loops over maps:

```cpp
// correct
for (const auto& [name, state] : states) { ... }
auto [it, inserted] = my_map.emplace(key, value);

// wrong
for (const auto& pair : states) {
    use(pair.first, pair.second);
}
auto result = my_map.emplace(key, value);
use(result.second);
```

---

## Template Definitions

Template function definitions go outside the namespace, same as non-templates:

```cpp
// declaration (inside namespace)
template <fixed_string Tag>
auto add(
    key default_key
) -> handle;

// definition (outside namespace)
template <gse::foo::fixed_string Tag>
auto gse::foo::add(const key default_key) -> handle {
    ...
}
```

---

## Formatting

The code panel's Format, format-on-save and `gse_format` produce this layout. It changes only whitespace and line breaks, plus three approved token moves: import order, trailing commas, and splitting a long statement ternary into if/else. Formatting a formatted file changes nothing. The limit is 100 display columns, with tabs counted to the next stop.

- **Annotation blocks**: if a `[[…]]` block has more than one item, each item goes on its own line. A block with one item stays inline. `[[` / `= a{},` / `= b,` / `]]`
- **Designated initializers**: inline when the list fits and has no multi-line nesting. Otherwise one member per line, with a trailing comma. `{ .x = 1, .y = 2 }`
- **Declarations with parameters**: one parameter per line, with `)` at the opener's indent. Definitions and in-class `{` definitions stay on one line, however long.
- **Call arguments**: a call that is wrapped, or that runs past the limit, takes one argument per line and puts `)` alone on the last line. When an expression ends in a call, only that call wraps: `x = a + f(` / `b,` / `c` / `);`. A call is never split if its only argument is one token, or if all its arguments are single tokens and the whole call fits in 16 columns.
- **Lambda arguments**: a multi-line lambda argument wraps the call. `[caps](params) {` sits on its own argument line, with `}` aligned under it.
- **Templates / requires**: `template <…>` goes on its own line, with a space before `<`. A leading or trailing `requires` also goes on its own line, at the declaration's indent. If a `template <…>` head or a `using x = T<…>;` alias runs past the limit, its parameters wrap one per line, with `>` or `>;` at the opener's indent. A long alias with no `<…>` to wrap stays on one line. A concept body stays on one line.
- **switch**: `case` sits one level in and its body one level deeper. `case x: return y;` is split onto two lines, and stacked labels and `case x: {` are kept.
- **else**: `}` / `else …` on its own line (Allman).
- **Enums**: one enumerator per line, with a trailing comma.
- **Imports**: module imports first, sorted A–Z, then a blank line, then `:partition` imports, sorted A–Z.
- **Braces**: a namespace, record or function body opens its `{` on the head line (K&R), and every brace adds one indent level. An empty body collapses to `{}`. A class head with attributes or `alignas` stays on one line if it fits, and otherwise breaks after the last attribute.
- **Blank lines**: no blank line right after `{`, right before `}`, or right after an access specifier, and never two blank lines in a row. The formatter never adds a blank line.
- **Joins**: ternaries, `&&`/`||` chains, arithmetic, bitwise and comparison operators, `=` continuations, and `::` splits all stay on one line, however long. A multi-line braced value or call stays attached to its `=`, `?` or `:` line, with its contents one level deeper. A long `return c ? a : b;` or `x = c ? a : b;` becomes an if/else.
- **Chains / pipelines**: each `.`/`->` link goes on its own line, operator first, one indent deeper. A pipeline continuation line starts with `|`.
- **Member-initializer lists**: `\t: a(x), b(y) {` stays on one line if it fits. Otherwise each initializer gets its own line with a leading comma.
- **Control headers** (`if`/`for`/`while`/`switch`): always on one line.
- **Statements**: one statement per line. A one-line `{ a; b; }` body is expanded.
- **Spacing**: write `if (`, `template <`, a space on each side of binary and assignment operators, `, `, no space after a unary operator, and `{ a, b }`. Anything else is left as written, including spacing between a name and `(`, and `<`, `>`, `>>` and `?:`.
- **Pointers/references**: `T& x`, `T* x`, `T&& x`.
- **Declarations**: one variable per declaration.
- **File hygiene**: tabs, no trailing whitespace, and exactly one final newline in the file's own line ending.
- **Left as written**: string-literal pieces, `<<` chains, comments, and preprocessor directives, which stay at column 0 while code is indented by scope.
