#include "sdkconfig.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2s_std.h"
#include "driver/sdmmc_host.h"
#include "driver/i2c_master.h"
#include "driver/usb_serial_jtag.h"

#include "esp_err.h"
#include "esp_log.h"
#include "esp_log_level.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_vfs_fat.h"
#include "esp_rom_sys.h"
#include "flac_bridge.h"

#include "sdmmc_cmd.h"

#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_st7789.h"


/*
 * ESP32-S3 portable music-player PCB bring-up firmware
 *
 * Uses the music already stored on the microSD card.
 * This bring-up revision scans and plays FLAC files from the microSD card.
 * FLAC is decoded with microFLAC, then sent over Philips/I2S to the
 * PCM5102A and TPA6132A2.
 */

static const char *TAG = "PLAYER";

/* ---------------------------- PCB PIN MAP ---------------------------- */

/* TFT, schematic page 5 */
#define PIN_TFT_BL      GPIO_NUM_4
#define PIN_TFT_CS      GPIO_NUM_5
#define PIN_TFT_DC      GPIO_NUM_6
#define PIN_TFT_RST     GPIO_NUM_7
#define PIN_TFT_MOSI    GPIO_NUM_15
#define PIN_TFT_SCK     GPIO_NUM_16

/* Physical buttons, active-low, schematic page 5 */
#define PIN_BTN_DOWN    GPIO_NUM_3
#define PIN_BTN_UP      GPIO_NUM_46

/* SDMMC, schematic page 5/6 */
#define PIN_SD_D1       GPIO_NUM_9
#define PIN_SD_D0       GPIO_NUM_10
#define PIN_SD_CLK      GPIO_NUM_11
#define PIN_SD_CD       GPIO_NUM_12
#define PIN_SD_CMD      GPIO_NUM_13
#define PIN_SD_D3       GPIO_NUM_14
#define PIN_SD_D2       GPIO_NUM_21

/* Audio, schematic page 5 */
#define PIN_I2S_BCLK    GPIO_NUM_42
#define PIN_I2S_DOUT    GPIO_NUM_41
#define PIN_I2S_LRCK    GPIO_NUM_40
#define PIN_DAC_XSMT    GPIO_NUM_39
#define PIN_AMP_EN      GPIO_NUM_38
#define PIN_AMP_G0      GPIO_NUM_1
#define PIN_AMP_G1      GPIO_NUM_2

/*
 * Dedicated ANO I2C nets from the FINAL schematic:
 *   ANO_SCL -> ESP32-S3 GPIO47
 *   ANO_SDA -> ESP32-S3 GPIO48
 *
 * GPIO17/18 are the separate main I2C bus and must NOT be used here.
 */
#define PIN_ANO_SDA     GPIO_NUM_48
#define PIN_ANO_SCL     GPIO_NUM_47
#define ANO_I2C_ADDR    0x49

/* ---------------------------- DISPLAY ---------------------------- */

#define LCD_HOST        SPI2_HOST
#define LCD_W           240
#define LCD_H           320
#define LCD_STRIP_H     40

static esp_lcd_panel_handle_t s_panel = NULL;
static uint16_t *s_fb = NULL;

/* RGB565, byte-swapped because ST7789 default data order is big-endian. */
static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t v = (uint16_t)(((r & 0xF8) << 8) |
                            ((g & 0xFC) << 3) |
                            (b >> 3));
    return (uint16_t)((v >> 8) | (v << 8));
}

/* UI palette */
#define C_BG        rgb565(10, 13, 20)
#define C_PANEL     rgb565(22, 27, 38)
#define C_PANEL2    rgb565(32, 39, 54)
#define C_TEXT      rgb565(238, 242, 248)
#define C_MUTED     rgb565(139, 149, 166)
#define C_ACCENT    rgb565(67, 210, 255)
#define C_GREEN     rgb565(90, 220, 145)
#define C_RED       rgb565(245, 96, 110)
#define C_YELLOW    rgb565(250, 205, 85)
#define C_BLACK     rgb565(0, 0, 0)

/*
 * Compact custom 5x7 font.
 * Rows are represented as 5 columns, bit0 = top pixel.
 * Lowercase is rendered as uppercase to keep the bring-up firmware small.
 */
static const uint8_t FONT_AZ[26][5] = {
    {0x7E,0x09,0x09,0x09,0x7E}, /* A */
    {0x7F,0x49,0x49,0x49,0x36}, /* B */
    {0x3E,0x41,0x41,0x41,0x22}, /* C */
    {0x7F,0x41,0x41,0x22,0x1C}, /* D */
    {0x7F,0x49,0x49,0x49,0x41}, /* E */
    {0x7F,0x09,0x09,0x09,0x01}, /* F */
    {0x3E,0x41,0x49,0x49,0x7A}, /* G */
    {0x7F,0x08,0x08,0x08,0x7F}, /* H */
    {0x00,0x41,0x7F,0x41,0x00}, /* I */
    {0x20,0x40,0x41,0x3F,0x01}, /* J */
    {0x7F,0x08,0x14,0x22,0x41}, /* K */
    {0x7F,0x40,0x40,0x40,0x40}, /* L */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* M */
    {0x7F,0x04,0x08,0x10,0x7F}, /* N */
    {0x3E,0x41,0x41,0x41,0x3E}, /* O */
    {0x7F,0x09,0x09,0x09,0x06}, /* P */
    {0x3E,0x41,0x51,0x21,0x5E}, /* Q */
    {0x7F,0x09,0x19,0x29,0x46}, /* R */
    {0x46,0x49,0x49,0x49,0x31}, /* S */
    {0x01,0x01,0x7F,0x01,0x01}, /* T */
    {0x3F,0x40,0x40,0x40,0x3F}, /* U */
    {0x1F,0x20,0x40,0x20,0x1F}, /* V */
    {0x3F,0x40,0x38,0x40,0x3F}, /* W */
    {0x63,0x14,0x08,0x14,0x63}, /* X */
    {0x07,0x08,0x70,0x08,0x07}, /* Y */
    {0x61,0x51,0x49,0x45,0x43}, /* Z */
};

static const uint8_t FONT_09[10][5] = {
    {0x3E,0x51,0x49,0x45,0x3E},
    {0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},
    {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1E},
};

static void glyph_for(char c, uint8_t out[5])
{
    memset(out, 0, 5);

    if (c >= 'a' && c <= 'z') c = (char)toupper((unsigned char)c);

    if (c >= 'A' && c <= 'Z') {
        memcpy(out, FONT_AZ[c - 'A'], 5);
        return;
    }
    if (c >= '0' && c <= '9') {
        memcpy(out, FONT_09[c - '0'], 5);
        return;
    }

    switch (c) {
        case ' ': break;
        case '.': out[2] = 0x60; break;
        case ':': out[2] = 0x24; break;
        case '-': out[0]=out[1]=out[2]=out[3]=out[4]=0x08; break;
        case '_': out[0]=out[1]=out[2]=out[3]=out[4]=0x40; break;
        case '/': out[0]=0x60; out[1]=0x18; out[2]=0x06; out[3]=0x01; break;
        case '>': out[1]=0x41; out[2]=0x22; out[3]=0x14; out[4]=0x08; break;
        case '<': out[0]=0x08; out[1]=0x14; out[2]=0x22; out[3]=0x41; break;
        case '[': out[1]=0x7F; out[2]=0x41; out[3]=0x41; break;
        case ']': out[1]=0x41; out[2]=0x41; out[3]=0x7F; break;
        case '+': out[2]=0x3E; out[0]=out[1]=out[3]=out[4]=0x08; break;
        case '%': out[0]=0x63; out[1]=0x13; out[2]=0x08; out[3]=0x64; out[4]=0x63; break;
        default:
            out[0]=0x02; out[1]=0x01; out[2]=0x51; out[3]=0x09; out[4]=0x06;
            break;
    }
}

static void fb_clear(uint16_t color)
{
    for (int i = 0; i < LCD_W * LCD_H; i++) s_fb[i] = color;
}

static void fb_rect(int x, int y, int w, int h, uint16_t color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    if (w <= 0 || h <= 0) return;

    for (int yy = y; yy < y + h; yy++) {
        uint16_t *row = &s_fb[yy * LCD_W + x];
        for (int xx = 0; xx < w; xx++) row[xx] = color;
    }
}

static void fb_outline(int x, int y, int w, int h, uint16_t color)
{
    fb_rect(x, y, w, 1, color);
    fb_rect(x, y + h - 1, w, 1, color);
    fb_rect(x, y, 1, h, color);
    fb_rect(x + w - 1, y, 1, h, color);
}

static void fb_char(int x, int y, char c, int scale, uint16_t color)
{
    uint8_t g[5];
    glyph_for(c, g);

    for (int col = 0; col < 5; col++) {
        for (int row = 0; row < 7; row++) {
            if (g[col] & (1U << row)) {
                fb_rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

static void fb_text(int x, int y, const char *s, int scale, uint16_t color)
{
    while (*s) {
        fb_char(x, y, *s++, scale, color);
        x += 6 * scale;
        if (x > LCD_W - 6 * scale) break;
    }
}

static void fb_text_center(int y, const char *s, int scale, uint16_t color)
{
    int len = (int)strlen(s);
    int width = len * 6 * scale;
    int x = (LCD_W - width) / 2;
    if (x < 0) x = 0;
    fb_text(x, y, s, scale, color);
}

static void lcd_flush(void)
{
    for (int y = 0; y < LCD_H; y += LCD_STRIP_H) {
        int h = LCD_STRIP_H;
        if (y + h > LCD_H) h = LCD_H - y;
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(
            s_panel, 0, y, LCD_W, y + h, &s_fb[y * LCD_W]));
    }
}

static void lcd_init(void)
{
    gpio_config_t bl = {
        .pin_bit_mask = 1ULL << PIN_TFT_BL,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&bl));
    gpio_set_level(PIN_TFT_BL, 0);

    spi_bus_config_t buscfg = {
        .mosi_io_num = PIN_TFT_MOSI,
        .miso_io_num = GPIO_NUM_NC,
        .sclk_io_num = PIN_TFT_SCK,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = LCD_W * LCD_STRIP_H * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = PIN_TFT_DC,
        .cs_gpio_num = PIN_TFT_CS,
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 1,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(
        (esp_lcd_spi_bus_handle_t)LCD_HOST, &io_cfg, &io));

    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_TFT_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_cfg, &s_panel));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));

    /* Common setting for IPS ST7789 modules. If colors look negative, change true to false. */
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    s_fb = heap_caps_malloc(
        LCD_W * LCD_H * sizeof(uint16_t),
        MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_fb) {
        ESP_LOGE(TAG, "Could not allocate LCD framebuffer");
        abort();
    }

    fb_clear(C_BG);
    lcd_flush();
    gpio_set_level(PIN_TFT_BL, 1);
}


/* ---------------------------- SD / MUSIC LIBRARY ---------------------------- */

#define MOUNT_POINT "/sdcard"
#define MAX_TRACKS  128
#define MAX_NAME    96
#define MAX_PATH    256
#define MAX_SCAN_DEPTH 12

typedef enum {
    PLAYER_AUDIO_NONE = 0,
    PLAYER_AUDIO_FLAC = 1,
} player_audio_type_t;

typedef struct {
    char name[MAX_NAME];
    char path[MAX_PATH];
    player_audio_type_t type;
} track_t;

static track_t s_tracks[MAX_TRACKS];
static int s_track_count = 0;
static int s_selected = 0;
static bool s_sd_mounted = false;
static sdmmc_card_t *s_card = NULL;
static char s_sd_status[64] = "NO SD";

static player_audio_type_t audio_type_from_name(const char *name)
{
    const char *ext = strrchr(name, '.');
    if (!ext || !ext[1]) return PLAYER_AUDIO_NONE;
    ext++;

    /*
     * FAT is exposing 8.3 aliases on this card, so ".flac" appears ".FLA".
     */
    if (strcasecmp(ext, "flac") == 0 || strcasecmp(ext, "fla") == 0)
        return PLAYER_AUDIO_FLAC;

    return PLAYER_AUDIO_NONE;
}

static player_audio_type_t audio_type_from_signature(FILE *f)
{
    uint8_t h[4] = {0};

    if (!f) return PLAYER_AUDIO_NONE;

    long old_pos = ftell(f);
    if (old_pos < 0) old_pos = 0;

    rewind(f);
    size_t got = fread(h, 1, sizeof(h), f);
    fseek(f, old_pos, SEEK_SET);

    if (got >= 4 && memcmp(h, "fLaC", 4) == 0)
        return PLAYER_AUDIO_FLAC;

    return PLAYER_AUDIO_NONE;
}

static const char *player_audio_type_name(player_audio_type_t type)
{
    return type == PLAYER_AUDIO_FLAC ? "FLAC" : "NONE";
}

static int track_cmp(const void *a, const void *b)
{
    const track_t *ta = (const track_t *)a;
    const track_t *tb = (const track_t *)b;
    return strcasecmp(ta->name, tb->name);
}

/*
 * Robust FAT directory scanner.
 *
 * The previous revision depended on stat() reporting S_IFREG/S_IFDIR exactly
 * as expected. The card mounted correctly but indexed zero songs, so this
 * version deliberately does NOT depend on stat() for discovery.
 *
 * Strategy:
 *   1. If an entry has a supported audio extension, try fopen() on it.
 *      If fopen works, it is a real file and is added immediately.
 *   2. Otherwise try opendir() on the entry. If that works, recurse.
 *
 * This works even when FATFS/dirent metadata is incomplete or d_type is
 * DT_UNKNOWN. It also preserves the user's existing Artist/Album folders.
 */
static void scan_directory_recursive(const char *dir_path, int depth)
{
    if (depth > MAX_SCAN_DEPTH || s_track_count >= MAX_TRACKS) return;

    DIR *d = opendir(dir_path);
    if (!d) {
        ESP_LOGW(TAG, "Cannot open directory: %s", dir_path);
        return;
    }

    struct dirent *ent;

    while ((ent = readdir(d)) != NULL && s_track_count < MAX_TRACKS) {
        if (strcmp(ent->d_name, ".") == 0 ||
            strcmp(ent->d_name, "..") == 0) {
            continue;
        }

        char full[MAX_PATH];
        int n = snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        if (n <= 0 || n >= (int)sizeof(full)) {
            ESP_LOGW(TAG, "Path too long, skipping an entry");
            continue;
        }

        /*
         * First try the entry as a file. This avoids depending on stat()
         * or d_type, both of which are unreliable with some FAT/VFS setups.
         */
        FILE *probe = fopen(full, "rb");

        if (probe) {
            player_audio_type_t type = audio_type_from_name(ent->d_name);

            /*
             * If the 8.3 alias has destroyed the original extension, detect
             * the file from its header instead.
             */
            if (type == PLAYER_AUDIO_NONE) {
                type = audio_type_from_signature(probe);
            }

            fclose(probe);

            if (type != PLAYER_AUDIO_NONE) {
                track_t *t = &s_tracks[s_track_count++];

                size_t name_len = strnlen(ent->d_name, sizeof(t->name) - 1);
                memcpy(t->name, ent->d_name, name_len);
                t->name[name_len] = '\0';

                size_t path_len = strnlen(full, sizeof(t->path) - 1);
                memcpy(t->path, full, path_len);
                t->path[path_len] = '\0';

                t->type = type;

                ESP_LOGI(TAG, "TRACK %d: %s", s_track_count, t->path);
            }

            /*
             * It opened as a file, so do not try to recurse into it even if
             * it was not an audio format we support.
             */
            continue;
        }

        /* If it didn't open as a file, try it as a directory. */
        DIR *sub = opendir(full);
        if (sub) {
            closedir(sub);
            scan_directory_recursive(full, depth + 1);
        }
    }

    closedir(d);
}

/* If no tracks are found, print raw directory names automatically so the
 * same full player firmware is also its own diagnostic build. */
static void dump_entries_recursive(const char *dir_path, int depth, int *printed)
{
    if (depth > MAX_SCAN_DEPTH || *printed >= 200) return;

    DIR *d = opendir(dir_path);
    if (!d) return;

    struct dirent *ent;

    while ((ent = readdir(d)) != NULL && *printed < 200) {
        if (strcmp(ent->d_name, ".") == 0 ||
            strcmp(ent->d_name, "..") == 0) {
            continue;
        }

        char full[MAX_PATH];
        int n = snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        if (n <= 0 || n >= (int)sizeof(full)) continue;

        ESP_LOGW(TAG, "RAW SD ENTRY: %s", full);
        (*printed)++;

        DIR *sub = opendir(full);
        if (sub) {
            closedir(sub);
            dump_entries_recursive(full, depth + 1, printed);
        }
    }

    closedir(d);
}

static void scan_tracks(void)
{
    s_track_count = 0;
    s_selected = 0;

    scan_directory_recursive(MOUNT_POINT, 0);

    qsort(s_tracks, s_track_count, sizeof(track_t), track_cmp);

    if (s_track_count == 0) {
        snprintf(s_sd_status, sizeof(s_sd_status), "NO MUSIC FOUND");
    } else if (s_track_count >= MAX_TRACKS) {
        snprintf(s_sd_status, sizeof(s_sd_status),
                 "%d TRACKS (INDEX FULL)", s_track_count);
    } else {
        snprintf(s_sd_status, sizeof(s_sd_status),
                 "SD OK - %d TRACKS", s_track_count);
    }

    ESP_LOGI(TAG, "Indexed %d music files", s_track_count);
    for (int i = 0; i < s_track_count; i++) {
        ESP_LOGI(TAG, "[%d] %s", i, s_tracks[i].path);
    }

    if (s_track_count == 0) {
        ESP_LOGW(TAG, "No supported tracks indexed. Dumping up to 200 raw SD entries:");
        int printed = 0;
        dump_entries_recursive(MOUNT_POINT, 0, &printed);
        ESP_LOGW(TAG, "Raw-entry dump complete: %d entries printed", printed);
    }
}

static esp_err_t sd_mount(void)
{
    esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {
        .format_if_mount_failed = false,
        .max_files = 16,
        .allocation_unit_size = 16 * 1024,
    };

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.max_freq_khz = SDMMC_FREQ_DEFAULT;

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 4;
    slot.clk = PIN_SD_CLK;
    slot.cmd = PIN_SD_CMD;
    slot.d0 = PIN_SD_D0;
    slot.d1 = PIN_SD_D1;
    slot.d2 = PIN_SD_D2;
    slot.d3 = PIN_SD_D3;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    slot.cd = GPIO_NUM_NC;

    ESP_LOGI(TAG, "Mounting SD card...");
    esp_err_t err = esp_vfs_fat_sdmmc_mount(
        MOUNT_POINT, &host, &slot, &mount_cfg, &s_card);

    if (err == ESP_OK) {
        s_sd_mounted = true;
        sdmmc_card_print_info(stdout, s_card);
        scan_tracks();
    } else {
        s_sd_mounted = false;
        snprintf(s_sd_status, sizeof(s_sd_status),
                 "SD: %s", esp_err_to_name(err));
        ESP_LOGE(TAG, "SD mount failed: %s", esp_err_to_name(err));
    }

    return err;
}

/* ---------------------------- AUDIO DECODER / I2S ---------------------------- */

static i2s_chan_handle_t s_i2s_tx = NULL;
static volatile bool s_playing = false;
static volatile bool s_stop_requested = false;
static volatile uint32_t s_file_pos = 0;
static volatile uint32_t s_file_size = 0;
static char s_play_name[MAX_NAME] = "";
static char s_play_path[MAX_PATH] = "";
static player_audio_type_t s_play_type = PLAYER_AUDIO_NONE;
static char s_audio_status[64] = "IDLE";

/*
 * Start conservatively. ANO Up/Down and console +/- change this live.
 */
static volatile int s_volume_percent = 25;
static volatile bool s_test_tone_active = false;

static void audio_gpio_init(void)
{
    gpio_config_t out_cfg = {
        .pin_bit_mask =
            (1ULL << PIN_DAC_XSMT) |
            (1ULL << PIN_AMP_EN) |
            (1ULL << PIN_AMP_G0) |
            (1ULL << PIN_AMP_G1),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&out_cfg));

    /* Safe startup: DAC muted, amp disabled, minimum hardware gain. */
    gpio_set_level(PIN_DAC_XSMT, 0);
    gpio_set_level(PIN_AMP_EN, 0);
    gpio_set_level(PIN_AMP_G0, 0);
    gpio_set_level(PIN_AMP_G1, 0);
}

#define AUDIO_DMA_DESC_NUM   8
#define AUDIO_DMA_FRAME_NUM  511

/*
 * 1024 stereo frames of 32-bit silence.
 * At 44.1 kHz this is ~23 ms; at 48 kHz it is ~21 ms.
 * That safely covers the DAC/amp unmute delays without starving I2S.
 */
static const int32_t s_audio_silence_32[1024 * 2] = {0};

static void i2s_init(void)
{
    i2s_chan_config_t chan_cfg =
        I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);

    /*
     * Give playback substantially more DMA headroom than the defaults.
     * 511 stereo 32-bit frames = 4088 bytes per descriptor, just below
     * the ESP32-S3 DMA descriptor payload limit.
     */
    chan_cfg.dma_desc_num = AUDIO_DMA_DESC_NUM;
    chan_cfg.dma_frame_num = AUDIO_DMA_FRAME_NUM;

    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &s_i2s_tx, NULL));

    i2s_std_config_t cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
            I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = PIN_I2S_BCLK,
            .ws = PIN_I2S_LRCK,
            .dout = PIN_I2S_DOUT,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_i2s_tx, &cfg));

    ESP_LOGI(TAG,
             "I2S ready: 32-bit PHILIPS/I2S BCLK=GPIO%d DATA=GPIO%d LRCK=GPIO%d DMA=%dx%d",
             PIN_I2S_BCLK, PIN_I2S_DOUT, PIN_I2S_LRCK,
             AUDIO_DMA_DESC_NUM, AUDIO_DMA_FRAME_NUM);
}

static esp_err_t i2s_set_rate(uint32_t rate)
{
    i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(rate);
    return i2s_channel_reconfig_std_clock(s_i2s_tx, &clk);
}

static void audio_safe_shutdown(void)
{
    /*
     * Mute the DAC before disabling the headphone amp/I2S so shutdown
     * transients do not reach the headphones.
     */
    gpio_set_level(PIN_DAC_XSMT, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    gpio_set_level(PIN_AMP_EN, 0);
    i2s_channel_disable(s_i2s_tx);
}

/* Context used by the C++ microFLAC bridge callback. */
typedef struct {
    bool output_started;
    uint32_t sample_rate;
    uint8_t channels;
    uint8_t source_bits;

    int32_t *i2s_buf;
    size_t i2s_buf_samples;
} flac_play_ctx_t;

static int flac_pcm_output_cb(
    const int32_t *pcm,
    size_t sample_count,
    uint32_t sample_rate,
    uint8_t channels,
    uint8_t source_bits,
    void *user)
{
    flac_play_ctx_t *ctx = (flac_play_ctx_t *)user;

    if (!ctx || !pcm || sample_count == 0)
        return 0;

    if (s_stop_requested)
        return 1;

    if (channels < 1 || channels > 2) {
        ESP_LOGE(TAG, "microFLAC: %u channels not supported", channels);
        snprintf(s_audio_status, sizeof(s_audio_status),
                 "%uCH UNSUPPORTED", channels);
        return -1;
    }

    if (!ctx->output_started) {
        ctx->sample_rate = sample_rate;
        ctx->channels = channels;
        ctx->source_bits = source_bits;

        ESP_LOGI(TAG,
                 "microFLAC decoded: %lu Hz, %u-bit, %u channel(s)",
                 (unsigned long)sample_rate,
                 source_bits,
                 channels);

        /*
         * microFLAC supplies signed 32-bit MSB-aligned PCM. Keep it in
         * 32-bit form all the way to the PCM5102A rather than truncating
         * to 16 bits first.
         */
        if (i2s_set_rate(sample_rate) != ESP_OK) {
            ESP_LOGE(TAG, "I2S sample-rate setup failed");
            snprintf(s_audio_status, sizeof(s_audio_status),
                     "I2S RATE ERROR");
            return -1;
        }

        if (i2s_channel_enable(s_i2s_tx) != ESP_OK) {
            ESP_LOGE(TAG, "I2S enable failed");
            snprintf(s_audio_status, sizeof(s_audio_status),
                     "I2S ENABLE ERROR");
            return -1;
        }

        /*
         * Feed enough 32-bit silence to keep DMA alive while the DAC and
         * headphone amplifier are brought out of mute.
         */
        size_t silence_written = 0;
        esp_err_t silence_err = i2s_channel_write(
            s_i2s_tx,
            s_audio_silence_32,
            sizeof(s_audio_silence_32),
            &silence_written,
            portMAX_DELAY);

        if (silence_err != ESP_OK ||
            silence_written != sizeof(s_audio_silence_32)) {
            ESP_LOGE(TAG, "I2S startup silence write failed");
            snprintf(s_audio_status, sizeof(s_audio_status),
                     "I2S START ERROR");
            return -1;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(PIN_DAC_XSMT, 1);
        vTaskDelay(pdMS_TO_TICKS(5));
        gpio_set_level(PIN_AMP_EN, 1);

        ctx->output_started = true;

        snprintf(s_audio_status, sizeof(s_audio_status),
                 "FLAC %luHZ %uBIT",
                 (unsigned long)sample_rate,
                 source_bits);
    }

    /*
     * microFLAC's sample_count is the number of interleaved PCM samples.
     * Stereo can therefore be copied 1:1. Mono is duplicated to L/R.
     */
    size_t out_samples =
        channels == 2 ? sample_count : sample_count * 2;

    if (ctx->i2s_buf_samples < out_samples) {
        size_t bytes = out_samples * sizeof(int32_t);

        /*
         * Prefer internal RAM for the staging buffer because the CPU touches
         * every sample. If internal RAM is too fragmented, fall back to PSRAM.
         */
        int32_t *new_buf = (int32_t *)heap_caps_realloc(
            ctx->i2s_buf,
            bytes,
            MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);

        if (!new_buf) {
            new_buf = (int32_t *)heap_caps_realloc(
                ctx->i2s_buf,
                bytes,
                MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        }

        if (!new_buf) {
            ESP_LOGE(TAG,
                     "microFLAC: no RAM for %u-byte 32-bit I2S buffer",
                     (unsigned)bytes);
            snprintf(s_audio_status, sizeof(s_audio_status),
                     "PCM BUFFER RAM");
            return -1;
        }

        ctx->i2s_buf = new_buf;
        ctx->i2s_buf_samples = out_samples;
    }

    /*
     * Apply software volume while the signal still has 32-bit precision.
     * volume is limited to 0..100, so the result cannot exceed the original
     * signed 32-bit sample magnitude.
     */
    int volume = s_volume_percent;

    if (channels == 2) {
        for (size_t i = 0; i < sample_count; i++) {
            int64_t scaled = ((int64_t)pcm[i] * volume) / 100;
            ctx->i2s_buf[i] = (int32_t)scaled;
        }
    } else {
        for (size_t i = 0; i < sample_count; i++) {
            int64_t scaled = ((int64_t)pcm[i] * volume) / 100;
            int32_t v = (int32_t)scaled;

            ctx->i2s_buf[i * 2] = v;
            ctx->i2s_buf[i * 2 + 1] = v;
        }
    }

    size_t bytes_to_write = out_samples * sizeof(int32_t);
    size_t written = 0;

    esp_err_t err = i2s_channel_write(
        s_i2s_tx,
        ctx->i2s_buf,
        bytes_to_write,
        &written,
        portMAX_DELAY);

    if (err != ESP_OK || written != bytes_to_write) {
        ESP_LOGE(TAG,
                 "microFLAC: I2S write failed: err=%s wrote=%u/%u",
                 esp_err_to_name(err),
                 (unsigned)written,
                 (unsigned)bytes_to_write);
        snprintf(s_audio_status, sizeof(s_audio_status),
                 "I2S WRITE ERROR");
        return -1;
    }

    return 0;
}

static void playback_task(void *arg)
{
    (void)arg;

    if (s_play_type != PLAYER_AUDIO_FLAC) {
        snprintf(s_audio_status, sizeof(s_audio_status),
                 "FLAC TEST BUILD");
        ESP_LOGE(TAG, "Current playback path is FLAC-only");
        s_playing = false;
        vTaskDelete(NULL);
        return;
    }

    struct stat st;
    if (stat(s_play_path, &st) == 0) {
        s_file_size = (uint32_t)st.st_size;
    } else {
        s_file_size = 0;
    }
    s_file_pos = 0;

    flac_play_ctx_t ctx = {0};

    snprintf(s_audio_status, sizeof(s_audio_status), "MICROFLAC OPEN");

    ESP_LOGI(TAG,
             "microFLAC PLAY: %s at volume=%d%%",
             s_play_path,
             s_volume_percent);
    const size_t probe_size = 36864;

    void *p = heap_caps_malloc(
        probe_size,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_32BIT);

    ESP_LOGI(TAG,
             "ALLOC TEST PSRAM|32BIT: %s ptr=%p",
             p ? "SUCCESS" : "FAIL",
             p);

    if (p) {
        heap_caps_free(p);
    }

    p = heap_caps_malloc(
        probe_size,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    ESP_LOGI(TAG,
             "ALLOC TEST PSRAM|8BIT: %s ptr=%p",
             p ? "SUCCESS" : "FAIL",
             p);

    if (p) {
        heap_caps_free(p);
    }

    p = heap_caps_malloc(
        probe_size,
        MALLOC_CAP_INTERNAL | MALLOC_CAP_32BIT);

    ESP_LOGI(TAG,
             "ALLOC TEST INTERNAL|32BIT: %s ptr=%p",
             p ? "SUCCESS" : "FAIL",
             p);

    if (p) {
        heap_caps_free(p);
    }
    int ret = flac_bridge_play_file(
        s_play_path,
        &s_stop_requested,
        flac_pcm_output_cb,
        &ctx);

    if (ctx.output_started) {
        audio_safe_shutdown();
    }

    heap_caps_free(ctx.i2s_buf);

    if (s_stop_requested) {
        if (strstr(s_audio_status, "ERROR") ||
            strstr(s_audio_status, "RAM") ||
            strstr(s_audio_status, "UNSUPPORTED")) {
            /* Keep useful error status. */
        } else {
            snprintf(s_audio_status, sizeof(s_audio_status), "STOPPED");
        }
    } else if (ret == 0) {
        snprintf(s_audio_status, sizeof(s_audio_status), "DONE");
        ESP_LOGI(TAG, "microFLAC playback finished");
    } else {
        snprintf(s_audio_status, sizeof(s_audio_status),
                 "FLAC ERR %d", ret);
        ESP_LOGE(TAG, "microFLAC playback failed: %d", ret);
    }

    s_stop_requested = false;
    s_playing = false;
    vTaskDelete(NULL);
}

static void stop_playback(void)
{
    if (!s_playing) return;

    s_stop_requested = true;

    for (int i = 0; i < 150 && s_playing; i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void stop_test_tone(void);

static void play_selected(void)
{
    if (!s_sd_mounted || s_track_count == 0) return;

    stop_test_tone();
    if (s_playing) stop_playback();

    ESP_LOGI(TAG,
             "PLAY request: track %d/%d path=%s type=%s volume=%d%%",
             s_selected + 1,
             s_track_count,
             s_tracks[s_selected].path,
             player_audio_type_name(s_tracks[s_selected].type),
             s_volume_percent);

    snprintf(s_play_name, sizeof(s_play_name), "%s",
             s_tracks[s_selected].name);
    snprintf(s_play_path, sizeof(s_play_path), "%s",
             s_tracks[s_selected].path);
    s_play_type = s_tracks[s_selected].type;

    s_stop_requested = false;
    s_playing = true;

    if (xTaskCreate(
            playback_task,
            "music_decode",
            12288,
            NULL,
            5,
            NULL) != pdPASS) {
        s_playing = false;
        snprintf(s_audio_status, sizeof(s_audio_status), "TASK CREATE FAIL");
    }
}


/* ---------------------------- AUDIO HARDWARE TEST TONE ---------------------------- */

static const int16_t s_tone_1khz_48[] = {
    0, 3133, 6212, 9184, 12000, 14610, 16971, 19040,
    20785, 22173, 23182, 23795, 24000, 23795, 23182, 22173,
    20785, 19040, 16971, 14610, 12000, 9184, 6212, 3133,
    0, -3133, -6212, -9184, -12000, -14610, -16971, -19040,
    -20785, -22173, -23182, -23795, -24000, -23795, -23182, -22173,
    -20785, -19040, -16971, -14610, -12000, -9184, -6212, -3133,
};

static void test_tone_task(void *arg)
{
    (void)arg;

    ESP_LOGI(TAG,
             "TEST TONE: continuous 1 kHz / 48 kHz / 32-bit stereo, volume=%d%%",
             s_volume_percent);

    if (i2s_set_rate(48000) != ESP_OK) {
        ESP_LOGE(TAG, "TEST TONE: I2S rate setup failed");
        s_test_tone_active = false;
        vTaskDelete(NULL);
        return;
    }

    if (i2s_channel_enable(s_i2s_tx) != ESP_OK) {
        ESP_LOGE(TAG, "TEST TONE: I2S enable failed");
        s_test_tone_active = false;
        vTaskDelete(NULL);
        return;
    }

    size_t written = 0;
    esp_err_t silence_err = i2s_channel_write(
        s_i2s_tx,
        s_audio_silence_32,
        sizeof(s_audio_silence_32),
        &written,
        portMAX_DELAY);

    if (silence_err != ESP_OK ||
        written != sizeof(s_audio_silence_32)) {
        ESP_LOGE(TAG, "TEST TONE: startup silence write failed");
        i2s_channel_disable(s_i2s_tx);
        s_test_tone_active = false;
        vTaskDelete(NULL);
        return;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PIN_DAC_XSMT, 1);
    vTaskDelay(pdMS_TO_TICKS(5));
    gpio_set_level(PIN_AMP_EN, 1);

    ESP_LOGI(TAG,
             "AUDIO ENABLED: XSMT GPIO%d=%d, AMP_EN GPIO%d=%d, G0=%d, G1=%d",
             PIN_DAC_XSMT, gpio_get_level(PIN_DAC_XSMT),
             PIN_AMP_EN, gpio_get_level(PIN_AMP_EN),
             gpio_get_level(PIN_AMP_G0),
             gpio_get_level(PIN_AMP_G1));

    /*
     * 480 stereo frames = 10 ms at 48 kHz.
     * Keep generating until stop_test_tone() clears s_test_tone_active.
     *
     * Static storage keeps the ~3.8 KB 32-bit tone buffer off the FreeRTOS
     * task stack.
     */
    static int32_t pcm[480 * 2];

    while (s_test_tone_active) {
        int volume = s_volume_percent;

        for (int i = 0; i < 480; i++) {
            int16_t base16 = s_tone_1khz_48[i % 48];

            /*
             * Convert the signed 16-bit table to MSB-aligned 32-bit PCM.
             * Multiplication is used instead of left-shifting a negative
             * signed value.
             */
            int32_t base32 = (int32_t)base16 * 65536;
            int64_t scaled = ((int64_t)base32 * volume) / 100;
            int32_t sample = (int32_t)scaled;

            pcm[i * 2] = sample;
            pcm[i * 2 + 1] = sample;
        }

        size_t block_written = 0;
        esp_err_t err = i2s_channel_write(
            s_i2s_tx,
            pcm,
            sizeof(pcm),
            &block_written,
            portMAX_DELAY);

        if (err != ESP_OK || block_written != sizeof(pcm)) {
            ESP_LOGE(TAG,
                     "TEST TONE: I2S write failed: err=%s wrote=%u/%u",
                     esp_err_to_name(err),
                     (unsigned)block_written,
                     (unsigned)sizeof(pcm));
            break;
        }
    }

    audio_safe_shutdown();
    s_test_tone_active = false;
    ESP_LOGI(TAG, "TEST TONE finished");
    vTaskDelete(NULL);
}

static void stop_test_tone(void)
{
    if (!s_test_tone_active) return;

    s_test_tone_active = false;

    /*
     * The tone task writes 10 ms blocks. Give it enough time to leave the
     * current write and run the normal mute/shutdown sequence.
     */
    vTaskDelay(pdMS_TO_TICKS(25));
}

static void start_test_tone(void)
{
    if (s_playing) stop_playback();
    stop_test_tone();

    s_test_tone_active = true;

    if (xTaskCreate(
            test_tone_task,
            "audio_test_tone",
            8192,
            NULL,
            5,
            NULL) != pdPASS) {
        s_test_tone_active = false;
        ESP_LOGE(TAG, "TEST TONE task create failed");
    }
}

static void stop_all_audio(void)
{
    stop_playback();
    stop_test_tone();
}


/* ---------------------------- PLAYER CONTROL HELPERS ---------------------------- */

static void player_adjust_volume(int delta)
{
    int v = s_volume_percent + delta;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    s_volume_percent = v;

    ESP_LOGI(TAG, "Volume = %d%%", v);
}

static void player_select_relative(int delta)
{
    if (s_track_count <= 0) return;

    s_selected += delta;

    while (s_selected < 0) {
        s_selected += s_track_count;
    }
    while (s_selected >= s_track_count) {
        s_selected -= s_track_count;
    }

    ESP_LOGI(TAG, "Selected %d/%d: %s",
             s_selected + 1,
             s_track_count,
             s_tracks[s_selected].name);
}

static void player_center_action(void)
{
    if (s_track_count <= 0) return;

    stop_test_tone();

    /*
     * Pressing center on the track that is already playing stops it.
     * If a different track is selected, center starts that track.
     */
    if (s_playing &&
        strcmp(s_play_path, s_tracks[s_selected].path) == 0) {
        stop_playback();
    } else {
        play_selected();
    }
}


/* ---------------------------- ANO SEESAW I2C CONTROL ---------------------------- */

/*
 * Adafruit ANO Rotary Encoder to I2C/STEMMA-QT adapter.
 *
 * Default seesaw address: 0x49
 * Product: 5740
 * Seesaw GPIO pins:
 *   1 SELECT
 *   2 UP
 *   3 LEFT
 *   4 DOWN
 *   5 RIGHT
 *
 * Encoder module: 0x11, position register 0x30.
 */

#define SEESAW_STATUS_BASE          0x00
#define SEESAW_STATUS_VERSION       0x02

#define SEESAW_GPIO_BASE            0x01
#define SEESAW_GPIO_DIRCLR_BULK     0x03
#define SEESAW_GPIO_BULK            0x04
#define SEESAW_GPIO_BULK_SET        0x05
#define SEESAW_GPIO_PULLENSET       0x0B

#define SEESAW_ENCODER_BASE         0x11
#define SEESAW_ENCODER_POSITION     0x30

#define ANO_PIN_SELECT              1
#define ANO_PIN_UP                  2
#define ANO_PIN_LEFT                3
#define ANO_PIN_DOWN                4
#define ANO_PIN_RIGHT               5

#define ANO_BUTTON_MASK             0x0000003EUL

static i2c_master_bus_handle_t s_i2c_bus = NULL;
static i2c_master_dev_handle_t s_ano_dev = NULL;
static bool s_ano_present = false;
static uint16_t s_ano_product = 0;
static int32_t s_ano_last_encoder = 0;
static uint32_t s_ano_last_gpio = ANO_BUTTON_MASK;
static int s_ano_i2c_failures = 0;

static esp_err_t seesaw_write(
    uint8_t module,
    uint8_t function,
    const uint8_t *payload,
    size_t payload_len)
{
    if (!s_ano_dev) return ESP_ERR_INVALID_STATE;

    uint8_t tx[10];
    if (payload_len > sizeof(tx) - 2) return ESP_ERR_INVALID_SIZE;

    tx[0] = module;
    tx[1] = function;

    if (payload_len > 0 && payload) {
        memcpy(&tx[2], payload, payload_len);
    }

    return i2c_master_transmit(
        s_ano_dev,
        tx,
        payload_len + 2,
        100);
}

static esp_err_t seesaw_read(
    uint8_t module,
    uint8_t function,
    uint8_t *data,
    size_t len)
{
    if (!s_ano_dev || !data || len == 0) return ESP_ERR_INVALID_ARG;

    uint8_t prefix[2] = { module, function };

    /*
     * Adafruit's seesaw driver performs a register-select write, waits a
     * few hundred microseconds, then performs a separate read transaction.
     */
    esp_err_t err = i2c_master_transmit(
        s_ano_dev, prefix, sizeof(prefix), 100);

    if (err != ESP_OK) return err;

    esp_rom_delay_us(500);

    return i2c_master_receive(
        s_ano_dev, data, len, 100);
}

static esp_err_t seesaw_read_u32(
    uint8_t module,
    uint8_t function,
    uint32_t *value)
{
    uint8_t b[4];

    esp_err_t err = seesaw_read(module, function, b, sizeof(b));
    if (err != ESP_OK) return err;

    *value =
        ((uint32_t)b[0] << 24) |
        ((uint32_t)b[1] << 16) |
        ((uint32_t)b[2] << 8) |
        ((uint32_t)b[3]);

    return ESP_OK;
}

static esp_err_t ano_configure_buttons(void)
{
    uint32_t mask = ANO_BUTTON_MASK;
    uint8_t be_mask[4] = {
        (uint8_t)(mask >> 24),
        (uint8_t)(mask >> 16),
        (uint8_t)(mask >> 8),
        (uint8_t)mask,
    };

    esp_err_t err;

    /* Input */
    err = seesaw_write(
        SEESAW_GPIO_BASE,
        SEESAW_GPIO_DIRCLR_BULK,
        be_mask,
        sizeof(be_mask));
    if (err != ESP_OK) return err;

    /* Enable pull resistors */
    err = seesaw_write(
        SEESAW_GPIO_BASE,
        SEESAW_GPIO_PULLENSET,
        be_mask,
        sizeof(be_mask));
    if (err != ESP_OK) return err;

    /* Select pull-up rather than pull-down */
    err = seesaw_write(
        SEESAW_GPIO_BASE,
        SEESAW_GPIO_BULK_SET,
        be_mask,
        sizeof(be_mask));

    return err;
}

static void ano_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .scl_io_num = PIN_ANO_SCL,
        .sda_io_num = PIN_ANO_SDA,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    ESP_LOGI(TAG, "ANO I2C: SDA=GPIO%d SCL=GPIO%d addr=0x%02X",
             PIN_ANO_SDA, PIN_ANO_SCL, ANO_I2C_ADDR);

    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_i2c_bus);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ANO: I2C bus init failed: %s",
                 esp_err_to_name(err));
        return;
    }

    err = i2c_master_probe(s_i2c_bus, ANO_I2C_ADDR, 100);
    if (err != ESP_OK) {
        ESP_LOGW(TAG,
                 "ANO probe failed on GPIO48/47 at 0x49: %s",
                 esp_err_to_name(err));
        return;
    }

    ESP_LOGI(TAG, "ANO probe ACK received at 0x49");

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = ANO_I2C_ADDR,
        .scl_speed_hz = 100000,
        .scl_wait_us = 20000,
    };

    err = i2c_master_bus_add_device(
        s_i2c_bus,
        &dev_cfg,
        &s_ano_dev);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ANO: add device failed: %s",
                 esp_err_to_name(err));
        return;
    }

    uint32_t version = 0;

    err = seesaw_read_u32(
        SEESAW_STATUS_BASE,
        SEESAW_STATUS_VERSION,
        &version);

    if (err != ESP_OK) {
        ESP_LOGW(TAG,
                 "ANO not detected at 0x%02X: %s",
                 ANO_I2C_ADDR,
                 esp_err_to_name(err));
        s_ano_dev = NULL;
        return;
    }

    s_ano_product = (uint16_t)(version >> 16);

    if (s_ano_product != 5740) {
        ESP_LOGW(TAG,
                 "ANO seesaw replied at 0x49, product=%u (expected 5740)",
                 (unsigned)s_ano_product);
    }

    err = ano_configure_buttons();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ANO button setup failed: %s",
                 esp_err_to_name(err));
        return;
    }

    uint32_t gpio = 0;
    uint32_t enc_u32 = 0;

    if (seesaw_read_u32(
            SEESAW_GPIO_BASE,
            SEESAW_GPIO_BULK,
            &gpio) == ESP_OK) {
        s_ano_last_gpio = gpio;
    }

    if (seesaw_read_u32(
            SEESAW_ENCODER_BASE,
            SEESAW_ENCODER_POSITION,
            &enc_u32) == ESP_OK) {
        s_ano_last_encoder = (int32_t)enc_u32;
    }

    s_ano_present = true;
    s_ano_i2c_failures = 0;

    ESP_LOGI(TAG,
             "ANO ready: addr=0x49 product=%u encoder=%ld",
             (unsigned)s_ano_product,
             (long)s_ano_last_encoder);
}

static void ano_poll(void)
{
    if (!s_ano_present || !s_ano_dev) return;

    uint32_t gpio = 0;
    uint32_t enc_u32 = 0;

    esp_err_t gpio_err = seesaw_read_u32(
        SEESAW_GPIO_BASE,
        SEESAW_GPIO_BULK,
        &gpio);

    esp_err_t enc_err = seesaw_read_u32(
        SEESAW_ENCODER_BASE,
        SEESAW_ENCODER_POSITION,
        &enc_u32);

    if (gpio_err != ESP_OK || enc_err != ESP_OK) {
        s_ano_i2c_failures++;

        if (s_ano_i2c_failures == 5) {
            ESP_LOGW(TAG,
                     "ANO I2C read errors; controls temporarily unavailable");
        }
        return;
    }

    s_ano_i2c_failures = 0;

    /*
     * GPIO bits are high when released and low when pressed.
     * Generate events only on the released->pressed edge.
     */
    uint32_t pressed =
        (s_ano_last_gpio & ~gpio) & ANO_BUTTON_MASK;

    s_ano_last_gpio = gpio;

    if (pressed & (1UL << ANO_PIN_UP)) {
        player_adjust_volume(+5);
    }

    if (pressed & (1UL << ANO_PIN_DOWN)) {
        player_adjust_volume(-5);
    }

    if (pressed & (1UL << ANO_PIN_LEFT)) {
        player_select_relative(-1);
    }

    if (pressed & (1UL << ANO_PIN_RIGHT)) {
        player_select_relative(+1);
    }

    if (pressed & (1UL << ANO_PIN_SELECT)) {
        player_center_action();
    }

    int32_t encoder = (int32_t)enc_u32;
    int32_t delta = encoder - s_ano_last_encoder;

    if (delta != 0) {
        /*
         * On this Adafruit seesaw encoder firmware, clockwise movement is
         * normally negative. Map clockwise to "next".
         *
         * Clamp a huge jump so an I2C glitch cannot race through the library.
         */
        if (delta > 16) delta = 16;
        if (delta < -16) delta = -16;

        int steps = (int)(delta < 0 ? -delta : delta);
        int direction = delta < 0 ? +1 : -1;

        for (int i = 0; i < steps; i++) {
            player_select_relative(direction);
        }

        s_ano_last_encoder = encoder;
    }
}

static void ano_print_status(void)
{
    printf("\n=== ANO STATUS ===\n");
    printf("present: %s\n", s_ano_present ? "YES" : "NO");
    printf("address: 0x49\n");

    if (s_ano_present) {
        printf("product: %u\n", (unsigned)s_ano_product);
        printf("encoder: %ld\n", (long)s_ano_last_encoder);
    }

    printf("volume: %d%%\n", s_volume_percent);
    printf("==================\n");
}



/* ---------------------------- SERIAL CONSOLE CONTROL ---------------------------- */

/*
 * idf_monitor forwards ordinary keyboard characters to the target.
 * This parser is intentionally tiny and non-blocking so it cannot stall the
 * player if no terminal is connected.
 *
 * Commands:
 *   p          play selected track
 *   s          stop
 *   n          select next track
 *   b          select previous track
 *   l          list tracks
 *   h          help
 *   1..N ENTER select that track and immediately play it
 */
static char s_console_num[8];
static size_t s_console_num_len = 0;

static void console_print_help(void)
{
    printf("\n=== PLAYER CONSOLE ===\n");
    printf("p = play selected FLAC (microFLAC)\n");
    printf("s = stop\n");
    printf("n = next track\n");
    printf("b = previous track\n");
    printf("l = list tracks\n");
    printf("+ = volume up 5%%\n");
    printf("- = volume down 5%%\n");
    printf("a = ANO status\n");
    printf("t = start continuous 1 kHz hardware test tone\n");
    printf("h = help\n");
    printf("1..%d + ENTER = select and play that track\n", s_track_count);
    printf("======================\n");
}

static void console_list_tracks(void)
{
    printf("\n=== TRACKS (%d) ===\n", s_track_count);
    for (int i = 0; i < s_track_count; i++) {
        printf("%c %2d: %s\n",
               i == s_selected ? '>' : ' ',
               i + 1,
               s_tracks[i].name);
    }
    printf("==================\n");
}

static void console_select_relative(int delta)
{
    if (s_track_count <= 0) {
        printf("No tracks indexed.\n");
        return;
    }

    player_select_relative(delta);

    printf("Selected %d/%d: %s\n",
           s_selected + 1,
           s_track_count,
           s_tracks[s_selected].name);
}

static void console_play_number_buffer(void)
{
    if (s_console_num_len == 0) {
        return;
    }

    s_console_num[s_console_num_len] = '\0';
    int requested = atoi(s_console_num);

    s_console_num_len = 0;
    s_console_num[0] = '\0';

    if (requested < 1 || requested > s_track_count) {
        printf("Track number must be 1..%d\n", s_track_count);
        return;
    }

    s_selected = requested - 1;

    printf("Console PLAY %d/%d: %s\n",
           s_selected + 1,
           s_track_count,
           s_tracks[s_selected].name);

    play_selected();
}

static bool s_usb_laptop_rx_ready = false;

static void console_init(void)
{
    /*
     * Your current sdkconfig has USB Serial/JTAG as a SECONDARY console.
     * ESP-IDF secondary consoles are output-only, which is why idf_monitor
     * showed "Writing to serial is timing out".
     *
     * Install/read the USB Serial/JTAG driver directly so keyboard input from
     * the same native USB cable works regardless of the stdio console choice.
     */
    if (!usb_serial_jtag_is_driver_installed()) {
        usb_serial_jtag_driver_config_t usb_cfg =
            USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();

        esp_err_t usb_err = usb_serial_jtag_driver_install(&usb_cfg);

        if (usb_err != ESP_OK && usb_err != ESP_ERR_INVALID_STATE) {
            ESP_LOGW(TAG, "Laptop USB RX install failed: %s",
                     esp_err_to_name(usb_err));
        }
    }

    s_usb_laptop_rx_ready = usb_serial_jtag_is_driver_installed();

    if (s_usb_laptop_rx_ready) {
        ESP_LOGI(TAG,
                 "Laptop controls READY on native USB Serial/JTAG (COM port)");
    } else {
        ESP_LOGW(TAG,
                 "Native USB RX unavailable; falling back to stdin");
    }

    /* Keep a non-blocking stdin fallback for a future UART-console build. */
    int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK);
    }

    setvbuf(stdin, NULL, _IONBF, 0);
    console_print_help();
}

static int console_read_char(char *ch)
{
    if (!ch) return 0;

    if (s_usb_laptop_rx_ready) {
        int n = usb_serial_jtag_read_bytes(ch, 1, 0);
        return n > 0 ? 1 : 0;
    }

    return read(STDIN_FILENO, ch, 1) == 1 ? 1 : 0;
}

static void console_poll(void)
{
    char ch;

    while (console_read_char(&ch) == 1) {
        if (ch == '\r' || ch == '\n') {
            console_play_number_buffer();
            continue;
        }

        if (ch >= '0' && ch <= '9') {
            if (s_console_num_len < sizeof(s_console_num) - 1) {
                s_console_num[s_console_num_len++] = ch;
            }
            continue;
        }

        /*
         * A non-numeric command cancels any partially entered track number.
         */
        s_console_num_len = 0;
        s_console_num[0] = '\0';

        switch ((char)tolower((unsigned char)ch)) {
            case 'p':
                if (s_track_count > 0) {
                    printf("Console PLAY selected %d/%d: %s\n",
                           s_selected + 1,
                           s_track_count,
                           s_tracks[s_selected].name);
                    play_selected();
                } else {
                    printf("No tracks indexed.\n");
                }
                break;

            case 's':
                printf("Console STOP ALL AUDIO\n");
                stop_all_audio();
                break;

            case 'n':
                console_select_relative(+1);
                break;

            case 'b':
                console_select_relative(-1);
                break;

            case 'l':
                console_list_tracks();
                break;

            case '+':
            case '=':
                player_adjust_volume(+5);
                printf("Volume %d%%\n", s_volume_percent);
                break;

            case '-':
            case '_':
                player_adjust_volume(-5);
                printf("Volume %d%%\n", s_volume_percent);
                break;

            case 'a':
                ano_print_status();
                break;

            case 't':
                printf("Console TEST TONE\n");
                start_test_tone();
                break;

            case 'h':
            case '?':
                console_print_help();
                break;

            default:
                /* Ignore terminal escape/control bytes and unrelated keys. */
                break;
        }
    }
}

/* ---------------------------- BUTTONS ---------------------------- */

typedef enum {
    BTN_EVT_NONE = 0,
    BTN_EVT_SHORT,
    BTN_EVT_LONG,
} button_event_t;

typedef struct {
    gpio_num_t pin;
    bool last_pressed;
    int64_t press_start_us;
    bool long_sent;
} button_t;

static button_t s_btn_up = { .pin = PIN_BTN_UP };
static button_t s_btn_down = { .pin = PIN_BTN_DOWN };

static void buttons_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << PIN_BTN_UP) | (1ULL << PIN_BTN_DOWN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));
}

static button_event_t button_poll(button_t *b)
{
    bool pressed = gpio_get_level(b->pin) == 0;
    int64_t now = esp_timer_get_time();

    if (pressed && !b->last_pressed) {
        b->press_start_us = now;
        b->long_sent = false;
    }

    if (pressed && !b->long_sent &&
        (now - b->press_start_us) >= 700000) {
        b->long_sent = true;
        b->last_pressed = true;
        return BTN_EVT_LONG;
    }

    if (!pressed && b->last_pressed) {
        int64_t held = now - b->press_start_us;
        b->last_pressed = false;

        if (!b->long_sent && held >= 40000) {
            return BTN_EVT_SHORT;
        }
    }

    b->last_pressed = pressed;
    return BTN_EVT_NONE;
}

/* ---------------------------- UI ---------------------------- */

static void basename_without_ext(const char *src, char *dst, size_t dstlen)
{
    snprintf(dst, dstlen, "%s", src);
    char *dot = strrchr(dst, '.');
    if (dot && dot != dst) {
        *dot = '\0';
    }
}

static void fit_text(char *s, size_t max_chars)
{
    if (strlen(s) <= max_chars) return;
    if (max_chars < 4) {
        s[max_chars] = '\0';
        return;
    }
    s[max_chars - 3] = '.';
    s[max_chars - 2] = '.';
    s[max_chars - 1] = '.';
    s[max_chars] = '\0';
}

static void draw_ui(void)
{
    fb_clear(C_BG);

    /* Header */
    fb_text(12, 10, "MUSIC", 2, C_TEXT);
    fb_text(12, 29, "ESP32-S3 PLAYER", 1, C_MUTED);

    if (s_sd_mounted) {
        fb_rect(176, 10, 52, 22, C_GREEN);
        fb_text(186, 18, "SD OK", 1, C_BLACK);
    } else {
        fb_rect(176, 10, 52, 22, C_RED);
        fb_text(183, 18, "NO SD", 1, C_BLACK);
    }

    fb_rect(12, 48, 216, 1, C_PANEL2);

    /* Track count/status */
    char line[64];
    snprintf(line, sizeof(line), "%s", s_sd_status);
    fit_text(line, 34);
    fb_text(12, 57, line, 1, s_sd_mounted ? C_GREEN : C_YELLOW);

    char vol_line[16];
    snprintf(vol_line, sizeof(vol_line), "VOL %d%%", s_volume_percent);
    fb_text(174, 57, vol_line, 1, C_ACCENT);

    /* Browser */
    fb_text(12, 76, "LIBRARY", 1, C_MUTED);

    if (!s_sd_mounted) {
        fb_rect(12, 94, 216, 96, C_PANEL);
        fb_outline(12, 94, 216, 96, C_PANEL2);
        fb_text_center(115, "INSERT FAT32 MICROSD", 1, C_TEXT);
        fb_text_center(135, "THEN RESET BOARD", 1, C_MUTED);
        fb_text_center(155, "KEEP YOUR MUSIC AS-IS", 1, C_ACCENT);
    }
    else if (s_track_count == 0) {
        fb_rect(12, 94, 216, 96, C_PANEL);
        fb_outline(12, 94, 216, 96, C_PANEL2);
        fb_text_center(115, "NO MUSIC FILES FOUND", 1, C_TEXT);
        fb_text_center(135, "MP3 FLAC M4A WAV OGG", 1, C_MUTED);
        fb_text_center(155, "AUTO DEBUG IN MONITOR", 1, C_ACCENT);
    }
    else {
        int first = s_selected - 2;
        if (first < 0) first = 0;
        if (first > s_track_count - 5) first = s_track_count - 5;
        if (first < 0) first = 0;

        for (int row = 0; row < 5; row++) {
            int idx = first + row;
            if (idx >= s_track_count) break;

            int y = 92 + row * 28;
            bool sel = idx == s_selected;

            fb_rect(12, y, 216, 24, sel ? C_PANEL2 : C_PANEL);

            if (sel) {
                fb_rect(12, y, 3, 24, C_ACCENT);
                fb_text(20, y + 8, ">", 1, C_ACCENT);
            }

            char name[40];
            basename_without_ext(s_tracks[idx].name, name, sizeof(name));
            fit_text(name, 28);

            fb_text(32, y + 8, name, 1, sel ? C_TEXT : C_MUTED);
        }
    }

    /* Now-playing card */
    int card_y = 238;
    fb_rect(12, card_y, 216, 54, C_PANEL);
    fb_outline(12, card_y, 216, 54, C_PANEL2);

    if (s_playing) {
        fb_text(20, card_y + 9, "PLAYING", 1, C_GREEN);

        char now_name[34];
        basename_without_ext(s_play_name, now_name, sizeof(now_name));
        fit_text(now_name, 28);
        fb_text(20, card_y + 23, now_name, 1, C_TEXT);

        int bar_x = 20;
        int bar_y = card_y + 40;
        int bar_w = 200;
        fb_rect(bar_x, bar_y, bar_w, 5, C_PANEL2);

        if (s_file_size > 0) {
            uint32_t p = (s_file_pos * (uint32_t)bar_w) / s_file_size;
            if (p > (uint32_t)bar_w) p = bar_w;
            fb_rect(bar_x, bar_y, (int)p, 5, C_ACCENT);
        }
    } else {
        fb_text(20, card_y + 9, "AUDIO", 1, C_MUTED);
        char st[36];
        size_t st_len = strnlen(s_audio_status, sizeof(st) - 1);
        memcpy(st, s_audio_status, st_len);
        st[st_len] = '\0';
        fit_text(st, 30);
        fb_text(20, card_y + 25, st, 1,
                strstr(st, "ERROR") || strstr(st, "BAD") ? C_RED : C_TEXT);
    }

    /* Controls footer */
    if (s_ano_present) {
        fb_text(12, 301, "WHEEL TRACK  CENTER PLAY", 1, C_MUTED);
        fb_text(12, 311, "UP/DN VOL  LEFT/RIGHT", 1, C_MUTED);
    } else {
        fb_text(12, 301, "UP/DN MOVE  HOLD UP PLAY", 1, C_MUTED);
        fb_text(12, 311, "HOLD DOWN STOP", 1, C_MUTED);
    }

    lcd_flush();
}

static void splash(void)
{
    fb_clear(C_BG);
    fb_rect(18, 82, 204, 116, C_PANEL);
    fb_outline(18, 82, 204, 116, C_PANEL2);
    fb_text_center(108, "ESP32-S3", 2, C_TEXT);
    fb_text_center(132, "MUSIC PLAYER", 2, C_ACCENT);
    fb_text_center(169, "FULL PLAYER V10 32BIT", 1, C_MUTED);
    lcd_flush();
    vTaskDelay(pdMS_TO_TICKS(800));
}

/* ---------------------------- MAIN ---------------------------- */

void app_main(void)
{
    printf("\nESP32-S3 MUSIC PLAYER - EXISTING SD LIBRARY\n");

    /*
     * V8 routes FLAC through microFLAC instead of Espressif's FLAC decoder.
     * This specifically avoids the frame-decode failures seen with the
     * existing library on the card.
     */

    audio_gpio_init();
    buttons_init();
    i2s_init();
    lcd_init();
    ano_init();

    splash();

    /*
     * The mechanical card-detect line is GPIO12 and should normally go low
     * with a card inserted. We print it for board bring-up, but mounting does
     * not depend on it.
     */
    gpio_set_direction(PIN_SD_CD, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_SD_CD, GPIO_PULLUP_ONLY);
    ESP_LOGI(TAG, "SD card detect GPIO12 level = %d",
             gpio_get_level(PIN_SD_CD));

    sd_mount();
    console_init();

    int64_t last_ui = 0;

    while (1) {
        console_poll();
        ano_poll();

        button_event_t up = button_poll(&s_btn_up);
        button_event_t down = button_poll(&s_btn_down);

        if (s_sd_mounted && s_track_count > 0) {
            if (up == BTN_EVT_SHORT) {
                player_select_relative(-1);
            }

            if (down == BTN_EVT_SHORT) {
                player_select_relative(+1);
            }

            if (up == BTN_EVT_LONG) {
                play_selected();
            }

            if (down == BTN_EVT_LONG) {
                stop_playback();
            }
        }

        int64_t now = esp_timer_get_time();
        if (now - last_ui >= 250000) {
            draw_ui();
            last_ui = now;
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

