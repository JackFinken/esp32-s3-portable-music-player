#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*flac_bridge_pcm_cb_t)(
    const int32_t *pcm,
    size_t sample_count,
    uint32_t sample_rate,
    uint8_t channels,
    uint8_t source_bits,
    void *user);

/*
 * Returns:
 *   0  normal end-of-file / user stop
 *  <0  decoder/file error
 */
int flac_bridge_play_file(
    const char *path,
    volatile bool *stop_requested,
    flac_bridge_pcm_cb_t pcm_cb,
    void *user);

#ifdef __cplusplus
}
#endif
