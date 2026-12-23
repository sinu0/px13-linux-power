// SPDX-License-Identifier: MIT
/* Correct ASUS PX13 NVPCF values before nvidia-powerd consumes them. */

#define _GNU_SOURCE

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define NV0000_CTRL_CMD_SYSTEM_NVPCF_GET_POWER_MODE_INFO 0x13bU
#define NVPCF_GET_DYNAMIC_2X 3U
#define NVIDIA_RM_CONTROL_REQUEST 0xc020462aUL
#define CONFIG_PATH "/run/px13-powerd/nvpcf-override.conf"
/* Tells px13-powerd that nvidia-powerd still goes through this filter. */
#define SEEN_PATH "/run/px13-powerd/nvpcf-seen"
#define BOARD_NAME_PATH "/sys/class/dmi/id/board_name"
#define SYS_VENDOR_PATH "/sys/class/dmi/id/sys_vendor"

struct nvos54_parameters {
	uint32_t client;
	uint32_t object;
	uint32_t command;
	uint32_t flags;
	uint64_t params;
	uint32_t params_size;
	int32_t status;
};

/*
 * Byte offsets in NV0000_CTRL_SYSTEM_NVPCF_GET_POWER_MODE_INFO_PARAMS, taken
 * from ctrl0000system.h of each driver branch. NVIDIA moves these fields
 * between branches, so the size of the structure selects the layout and an
 * unknown size is left alone.
 */
struct nvpcf_layout {
    uint32_t params_size;
    uint8_t subfunc;
    uint8_t ctgp_offset_mw;
    uint8_t max_output_offset_mw;
    uint8_t enable_for_ac;
    uint8_t version;
};

static const struct nvpcf_layout nvpcf_layouts[] = {
    { 884, 16, 20, 28, 72, 74 }, /* 610 */
    { 876, 16, 20, 28, 64, 66 }, /* 615 */
    { 896, 20, 24, 32, 68, 70 }, /* 620 */
};

struct override_config {
	int enabled;
	int ctgp_offset_mw;
	int max_output_offset_mw;
};

typedef int (*real_ioctl_fn)(int, unsigned long, void *);

static real_ioctl_fn resolve_ioctl(void)
{
	static real_ioctl_fn function;

	if (!function)
		function = (real_ioctl_fn)dlsym(RTLD_NEXT, "ioctl");
	return function;
}

static bool read_config(struct override_config *config)
{
	char buffer[256] = { 0 };
	FILE *file;
	struct stat metadata;

	file = fopen(CONFIG_PATH, "re");
	if (!file)
		return false;
	if (fstat(fileno(file), &metadata) || metadata.st_uid != 0 ||
	    (metadata.st_mode & (S_IWGRP | S_IWOTH))) {
		fclose(file);
		return false;
	}
	if (!fread(buffer, 1, sizeof(buffer) - 1, file) && ferror(file)) {
		fclose(file);
		return false;
	}
	fclose(file);

	return sscanf(buffer,
		      "enabled=%d\nctgp_offset_mw=%d\nmax_output_offset_mw=%d",
		      &config->enabled, &config->ctgp_offset_mw,
		      &config->max_output_offset_mw) == 3;
}

static bool read_dmi_value(const char *path, char *value, size_t size)
{
	FILE *file = fopen(path, "re");

	if (!file)
		return false;
	if (!fgets(value, size, file))
		value[0] = '\0';
	fclose(file);
	value[strcspn(value, "\r\n")] = '\0';
	return value[0] != '\0';
}

static bool is_px13_board(void)
{
	static int cached_result = -1;
	char board_name[32] = { 0 };
	char sys_vendor[32] = { 0 };

	if (cached_result >= 0)
		return cached_result;

	if (!read_dmi_value(BOARD_NAME_PATH, board_name, sizeof(board_name)) ||
	    !read_dmi_value(SYS_VENDOR_PATH, sys_vendor, sizeof(sys_vendor))) {
		cached_result = 0;
		return false;
	}
	cached_result = strcmp(board_name, "HN7306WV") == 0 &&
		strcmp(sys_vendor, "ASUSTeK COMPUTER INC.") == 0;
	return cached_result;
}

/* Returns the layout of a dynamic-parameters response, or NULL for others. */
static const struct nvpcf_layout *dynamic_layout(const uint8_t *params,
                         uint32_t params_size)
{
    for (size_t i = 0; i < sizeof(nvpcf_layouts) / sizeof(*nvpcf_layouts); i++) {
        const struct nvpcf_layout *layout = &nvpcf_layouts[i];
        uint32_t subfunc;

        if (layout->params_size != params_size)
            continue;
        memcpy(&subfunc, params + layout->subfunc, sizeof(subfunc));
        return subfunc == NVPCF_GET_DYNAMIC_2X &&
            params[layout->version] >= 0x20 &&
            params[layout->version] <= 0x25 ? layout : NULL;
    }
    return NULL;
}

static bool config_valid(const struct override_config *config)
{
    return config->enabled == 1 &&
        config->ctgp_offset_mw >= 0 && config->ctgp_offset_mw <= 40000 &&
        config->max_output_offset_mw >= 0 &&
        config->max_output_offset_mw <= 40000 &&
        config->ctgp_offset_mw + config->max_output_offset_mw <= 40000;
}

static int32_t exchange(uint8_t *field, int32_t value)
{
    int32_t old;

    memcpy(&old, field, sizeof(old));
    memcpy(field, &value, sizeof(value));
    return old;
}

static void override_nvpcf(unsigned long request, void *argument)
{
    static bool logged;
    struct nvos54_parameters *control = argument;
    const struct nvpcf_layout *layout;
    struct override_config config;
    uint8_t *params;
    int32_t old_ctgp;
    int32_t old_max;
    int seen;

    if (request != NVIDIA_RM_CONTROL_REQUEST || !is_px13_board() || !control ||
        control->command !=
            NV0000_CTRL_CMD_SYSTEM_NVPCF_GET_POWER_MODE_INFO ||
        control->status != 0 || !control->params)
        return;

    params = (uint8_t *)(uintptr_t)control->params;
    layout = dynamic_layout(params, control->params_size);
    if (!layout)
        return;

    seen = open(SEEN_PATH, O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
    if (seen >= 0)
        close(seen);

    if (!params[layout->enable_for_ac] || !read_config(&config) ||
        !config_valid(&config))
        return;

    old_ctgp = exchange(params + layout->ctgp_offset_mw,
                config.ctgp_offset_mw);
    old_max = exchange(params + layout->max_output_offset_mw,
               config.max_output_offset_mw);

    if (!logged) {
        dprintf(STDERR_FILENO,
            "PX13 NVPCF override: cTGP %d->%d mW, DB max %d->%d mW\n",
            old_ctgp, config.ctgp_offset_mw, old_max,
            config.max_output_offset_mw);
        logged = true;
    }
}

int ioctl(int fd, unsigned long request, ...)
{
	va_list arguments;
	void *argument;
	real_ioctl_fn real_ioctl;
	int result;

	va_start(arguments, request);
	argument = va_arg(arguments, void *);
	va_end(arguments);

	real_ioctl = resolve_ioctl();
	if (!real_ioctl) {
		errno = ENOSYS;
		return -1;
	}

	result = real_ioctl(fd, request, argument);
	if (result == 0)
		override_nvpcf(request, argument);
	return result;
}
