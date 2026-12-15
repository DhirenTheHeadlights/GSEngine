bool hf_closed(uint i, uint k) {
    return gate[0] != 0u && i >= pc.region_i0 && i < pc.region_i1 && k >= pc.region_k0 && k < pc.region_k1;
}
