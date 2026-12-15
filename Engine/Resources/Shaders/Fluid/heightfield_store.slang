static const int64_t hf_store_max = 0x7FFFFFFF;

int hf_hold(int64_t amount, inout int64_t overflowed) {
    int64_t kept = min(amount, hf_store_max);
    overflowed += amount - kept;
    return int(kept);
}

uint hf_low(int64_t amount) {
    return uint(amount & int64_t(0xFFFFFFFF));
}

uint hf_high(int64_t amount) {
    return uint(amount >> 32);
}
