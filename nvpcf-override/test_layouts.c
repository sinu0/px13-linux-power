// SPDX-License-Identifier: MIT
/* Checks that each known driver layout is recognized and others are refused. */

#include "nvpcf_override.c"

#include <assert.h>

int main(void)
{
    uint32_t subfunc = NVPCF_GET_DYNAMIC_2X;

    for (size_t i = 0; i < sizeof(nvpcf_layouts) / sizeof(*nvpcf_layouts); i++) {
        const struct nvpcf_layout *layout = &nvpcf_layouts[i];
        uint8_t params[1024] = { 0 };

        assert(!dynamic_layout(params, layout->params_size));
        memcpy(params + layout->subfunc, &subfunc, sizeof(subfunc));
        assert(!dynamic_layout(params, layout->params_size));
        params[layout->version] = 0x20;
        assert(dynamic_layout(params, layout->params_size) == layout);
        assert(!dynamic_layout(params, layout->params_size + 8));

        assert(exchange(params + layout->ctgp_offset_mw, 15000) == 0);
        assert(exchange(params + layout->ctgp_offset_mw, 0) == 15000);
    }

    assert(config_valid(&(struct override_config){ 1, 15000, 25000 }));
    assert(!config_valid(&(struct override_config){ 1, 20000, 25000 }));
    assert(!config_valid(&(struct override_config){ 1, -1000, 5000 }));
    assert(!config_valid(&(struct override_config){ 0, 0, 5000 }));
    return 0;
}
