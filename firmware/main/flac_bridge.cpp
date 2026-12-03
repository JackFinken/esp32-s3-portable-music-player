#include "flac_bridge.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "micro_flac/flac_decoder.h"
#include "esp_heap_caps.h"

using micro_flac::FLACDecoder;

static const char *TAG = "MICROFLAC";

/*
 * Streaming wrapper designed for FATFS files on ESP-IDF.
 * It preserves unconsumed input bytes and appends new bytes when the decoder
 * reports NEED_MORE_DATA.
 */
extern "C" int flac_bridge_play_file(
    const char *path,
    volatile bool *stop_requested,
    flac_bridge_pcm_cb_t pcm_cb,
    void *user)
{
    if (!path || !pcm_cb) {
        return -100;
    }

    FILE *f = fopen(path, "rb");
    if (!f) {
        ESP_LOGE(TAG, "fopen failed: %s", path);
        return -101;
    }

    FLACDecoder decoder;

    /*
     * Keep CRC checking enabled. If these files were actually corrupt, this
     * gives us a meaningful decoder error instead of hiding it.
     */
    decoder.set_crc_check_enabled(true);

    const size_t initial_input_capacity = 8 * 1024;
    const size_t max_input_capacity = 256 * 1024;

    size_t input_capacity = initial_input_capacity;
    uint8_t *input = (uint8_t *)heap_caps_malloc(
     input_capacity,
     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    int32_t *output = nullptr;
    size_t output_capacity_samples = 0;

    if (!input) {
        fclose(f);
        return -102;
    }

    size_t have = 0;
    bool eof = false;
    bool header_ready = false;

    uint32_t sample_rate = 0;
    uint8_t channels = 0;
    uint8_t bits = 0;

    int final_ret = 0;

    while (!(stop_requested && *stop_requested)) {
        /*
         * Add more file data whenever there is room. We do not overwrite
         * bytes the decoder did not consume.
         */
        if (!eof && have < input_capacity) {
            size_t room = input_capacity - have;
            size_t got = fread(input + have, 1, room, f);

            have += got;

            if (got < room) {
                if (feof(f)) {
                    eof = true;
                } else if (ferror(f)) {
                    ESP_LOGE(TAG, "SD read error");
                    final_ret = -103;
                    break;
                }
            }
        }

        if (have == 0) {
            if (eof) {
                break;
            }
            continue;
        }

        size_t consumed = 0;
        size_t samples_decoded = 0;

        auto result = decoder.decode(
            input,
            have,
            output,
            output_capacity_samples,
            consumed,
            samples_decoded);

        if (consumed > have) {
            ESP_LOGE(TAG,
                     "decoder reported invalid consumed count %u > %u",
                     (unsigned)consumed,
                     (unsigned)have);
            final_ret = -104;
            break;
        }

        if (consumed > 0) {
            size_t left = have - consumed;

            if (left > 0) {
                memmove(input, input + consumed, left);
            }

            have = left;
        }

        if (result == micro_flac::FLAC_DECODER_HEADER_READY) {
            const auto &info = decoder.get_stream_info();

            sample_rate = info.sample_rate();
            channels = info.num_channels();
            bits = info.bits_per_sample();

            output_capacity_samples =
                decoder.get_output_buffer_size_samples();

            if (sample_rate == 0 ||
                channels == 0 ||
                output_capacity_samples == 0) {
                ESP_LOGE(TAG, "invalid STREAMINFO");
                final_ret = -105;
                break;
            }

            ESP_LOGI(TAG,
         "FLAC output buffer request: %u samples = %u bytes",
         (unsigned)output_capacity_samples,
         (unsigned)(output_capacity_samples * sizeof(int32_t)));

            ESP_LOGI(TAG,
                     "Heap: free=%u largest=%u",
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT),
                     (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

            output = (int32_t *)heap_caps_malloc(
                output_capacity_samples * sizeof(int32_t),
                MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);            if (!output) {
                ESP_LOGE(TAG,
                         "no RAM for %u output samples",
                         (unsigned)output_capacity_samples);
                final_ret = -106;
                break;
            }

            header_ready = true;

            ESP_LOGI(TAG,
                     "STREAMINFO: %lu Hz, %u-bit, %u ch, max block=%u, output=%u samples",
                     (unsigned long)sample_rate,
                     bits,
                     channels,
                     (unsigned)info.max_block_size(),
                     (unsigned)output_capacity_samples);

            continue;
        }

        if (result == micro_flac::FLAC_DECODER_SUCCESS) {
            if (!header_ready || !output) {
                ESP_LOGE(TAG, "frame decoded before STREAMINFO");
                final_ret = -107;
                break;
            }

            if (samples_decoded > 0) {
                int cb = pcm_cb(
                    output,
                    samples_decoded,
                    sample_rate,
                    channels,
                    bits,
                    user);

                if (cb != 0) {
                    final_ret = cb > 0 ? 0 : -108;
                    break;
                }
            }

            continue;
        }

        if (result == micro_flac::FLAC_DECODER_NEED_MORE_DATA) {
            if (eof) {
                /*
                 * At EOF, NEED_MORE_DATA after all complete frames have been
                 * emitted simply means there is no next complete frame.
                 */
                if (have == 0) {
                    final_ret = 0;
                    break;
                }

                ESP_LOGW(TAG,
                         "EOF with %u undecoded byte(s)",
                         (unsigned)have);
                final_ret = 0;
                break;
            }

            /*
             * If no bytes were consumed and the input buffer is full, grow it
             * instead of overwriting the pending partial frame/metadata.
             */
            if (consumed == 0 && have == input_capacity) {
                if (input_capacity >= max_input_capacity) {
                    ESP_LOGE(TAG,
                             "decoder needs more than %u input bytes",
                             (unsigned)max_input_capacity);
                    final_ret = -109;
                    break;
                }

                size_t new_capacity = input_capacity * 2;
                if (new_capacity > max_input_capacity) {
                    new_capacity = max_input_capacity;
                }

                uint8_t *grown =
                    (uint8_t *)heap_caps_realloc(
                        input,
                        new_capacity,
                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
                if (!grown) {
                    ESP_LOGE(TAG, "cannot grow input buffer");
                    final_ret = -110;
                    break;
                }

                input = grown;
                input_capacity = new_capacity;

                ESP_LOGI(TAG,
                         "grew FLAC input buffer to %u bytes",
                         (unsigned)input_capacity);
            }

            continue;
        }

        if (result == micro_flac::FLAC_DECODER_END_OF_STREAM) {
            final_ret = 0;
            break;
        }

        ESP_LOGE(TAG,
                 "microFLAC decoder error %d",
                 (int)result);
        final_ret = (int)result;
        if (final_ret >= 0) final_ret = -111;
        break;
    }

    free(output);
    free(input);
    fclose(f);

    return final_ret;
}
