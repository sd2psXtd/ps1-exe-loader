#include "launch.h"
#include "platform.h"
extern const uint8_t app_loader_begin[], app_loader_end[];
extern void app_exe_handoff(void) __attribute__((noreturn));
static mcfs_file_t executable_file = {0xff};
static mcfs_t executable_fs;
int psx_launch(mcfs_t *fs, const char *path, unsigned slot,
               psx_launch_status_t status, void *context) {
    psx_exe_t exe;
    psx_loader_request_t *request = (psx_loader_request_t *)PSX_LOADER_REQUEST_ADDRESS;
    uint32_t size = (uint32_t)((uintptr_t)app_loader_end - (uintptr_t)app_loader_begin);
    unsigned length = 0;
    int error;
    if (!fs || !path || slot > 1 || fs->slot != slot ||
        size > PSX_LOADER_REQUEST_ADDRESS - PSX_LOADER_ADDRESS)
        return MMCE_FS_ARGUMENT;
    while (path[length] && length < MCFS_NAME_MAX - 1U) ++length;
    if (!length || path[length]) return MMCE_FS_ARGUMENT;
    if (executable_file.handle != 0xff) {
        error = mcfs_close(&executable_fs, &executable_file);
        if (error && error != MMCE_FS_RESULT_BAD_HANDLE) return error;
    }
    if (status) status(context, "VALIDATING PS-X EXECUTABLE");
    for (unsigned i = 0; i < sizeof(executable_fs); ++i)
        ((volatile uint8_t *)&executable_fs)[i] = ((const uint8_t *)fs)[i];
    error = mcfs_open(&executable_fs, path, MMCE_FS_OPEN_READ, &executable_file);
    if (error) return error;
    error = psx_exe_read_header(&executable_fs, &executable_file, &exe);
    {
        int close_error = mcfs_close(&executable_fs, &executable_file);
        if (!error) error = close_error;
    }
    if (error) return error;
    if (status) status(context, "STARTING EXECUTABLE LOADER");
    request->slot = slot;
    request->reload = fs->reload;
    request->read_ack = (uint8_t)fs->read_ack;
    for (unsigned i = 0; i <= length; ++i) request->path[i] = path[i];
    for (uint32_t i = 0; i < size; ++i)
        ((volatile uint8_t *)PSX_LOADER_ADDRESS)[i] = app_loader_begin[i];
    platform_init();
    app_exe_handoff();
}
