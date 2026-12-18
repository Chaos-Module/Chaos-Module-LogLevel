/* SPDX-License-Identifier: Apache-2.0 */
#include <assert.h>
#include <string.h>
#include "../src/main.c"
static int current, writes, fail, length = -2, legacy_reads;
static uint8_t saved[6];
static int32_t exchange(uint32_t owner, int32_t value) {
    assert(owner == 42);
    if (value != -1) { current = value; ++writes; }
    return current;
}
static int32_t read_local(uint32_t owner, uint8_t *out, uint32_t capacity) {
    assert(owner == 42 && capacity == 6);
    if (length == 6) memcpy(out, saved, 6);
    return length;
}
static int32_t legacy(uint32_t owner, uint8_t *out, uint32_t capacity) {
    ++legacy_reads;
    memcpy(out, "LOG1\x00\xff", 6);
    return 6;
}
static int32_t save(uint32_t owner, const uint8_t *in, uint32_t n) {
    assert(owner == 42 && n == 6);
    if (fail) return -5;
    memcpy(saved, in, n);
    length = n;
    return 0;
}
static void redraw(uint32_t owner) { assert(owner == 42); }
int main(void) {
    cube_log_mask_host table = {.log_mask = exchange};
    cube_host_v1 *h = (void *)&table;
    cube_settings_host_v1 *s = (void *)h;
    h->owner = 42; h->abi = 1; h->redraw = redraw;
    s->read_config = read_local; s->write_config = save;
    assert(activate(h) < 0);
    h->size = sizeof table;
    assert(!activate(h) && !writes);
    deactivate();
    ((cube_model_host *)(void *)h)->read_legacy = legacy;
    current = 255;
    assert(!activate(h) && current == 0 && writes == 1);
    for (int mask = 0; mask < 256; ++mask) {
        for (int i = 0; i < 8; ++i) {
            current = mask;
            assert(!event(0, i+1) && current == (mask ^ (1 << i)));
            assert(!memcmp(saved, "LOG1", 4) && saved[4] == current && saved[5] == 255-current);
        }
    }
    assert(event(1, 1) < 0 && event(0, 0) < 0 && event(0, 11) < 0);
    assert(!event(0, ONLY_EMERG) && current == 1);
    fail = 1;
    assert(!event(0, DISABLE_ALL) && !current && notice && saved[4] == 1);
    assert(!deactivate() && event(0, 1) < 0);
    assert(!activate(h) && current == 1);
    saved[5] = 0;
    current = 127;
    for (length = 6; length > 0; --length) {
        deactivate();
        assert(!activate(h) && current == 127 && notice);
    }
    length = -28;
    deactivate();
    assert(!activate(h) && current == 127 && legacy_reads == 1);
}
