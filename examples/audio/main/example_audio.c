// example: bsp_audio —— 播放与录音.
//
// 演示:
//   1. 纯播放会话: 生成 1 kHz 正弦波, 播放 2 秒
//   2. 带录音的会话: 麦克风录 2 秒, 打印电平
//   3. full-duplex: 播 + 录同时进行 (板上支持时)
//
// 三个核心概念:
//   - 一次 open = 一个会话: 一个 I2S 时钟域 + 一种格式 + 一条可选录音路径.
//   - record_channel_mask 决定录音帧的布局. 只接受三种:
//       0                          纯播放
//       MIC1|MIC2                  16-bit stereo (I2S)
//       MIC1|MIC2|LOOPBACK         16-bit 3 通道 (TDM)
//   - LOOPBACK 是"把播放输出回采回来"的参考信号 (ES8311 输出 -> ES7210 MIC3),
//     不是第三个麦克风. BSP 不做 AEC, 回采信号交给应用自己用.
//
// 采样率只接受标准集: 8000/11025/12000/16000/22050/24000/32000/44100/48000.

#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include "bsp_audio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "example_audio";

#define SAMPLE_RATE 16000
#define TONE_HZ 1000
#define PLAY_SECONDS 2
#define IO_TIMEOUT_MS 500
// 播放块: 播 20 ms 再写下一块, 便于观察进度.
#define CHUNK_FRAMES 320

static int16_t s_tone[CHUNK_FRAMES];

// 生成一块单声道正弦波. play_write 只收单声道 (BSP 内部喂左声道).
static void fill_tone(int16_t *buf, size_t frames, uint32_t phase_step, uint32_t *phase)
{
    for (size_t i = 0; i < frames; ++i) {
        // 用整数相位推进, 避免浮点累积误差.
        const float s = sinf(2.0f * (float)M_PI * (float)(*phase) / 65536.0f);
        buf[i] = (int16_t)(s * 8000.0f);
        *phase = (*phase + phase_step) & 0xFFFFu;
    }
}

// ---- 1. 纯播放 ----
static void demo_playback(void)
{
    bsp_audio_config_t cfg = bsp_audio_default_config();
    cfg.sample_rate = SAMPLE_RATE;
    cfg.record_channel_mask = 0; // 纯播放, 不开录音路径

    bsp_audio_handle_t audio = NULL;
    esp_err_t ret = bsp_audio_open(&cfg, &audio);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "playback open failed: %s", esp_err_to_name(ret));
        return;
    }

    bsp_audio_desc_t const *desc = bsp_audio_get_desc();
    ESP_LOGI(TAG, "session: %u Hz, playback=%d record=%d full_duplex=%d",
             (unsigned)cfg.sample_rate, desc->has_playback, desc->has_record,
             desc->supports_full_duplex);

    (void)bsp_audio_play_set_volume(audio, 80);
    ret = bsp_audio_play_start(audio);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "play_start failed: %s", esp_err_to_name(ret));
        (void)bsp_audio_close(audio);
        return;
    }

    // 相位步长: 每个采样点前进多少 (65536 = 一整圈).
    const uint32_t phase_step = (uint32_t)((uint64_t)TONE_HZ * 65536u / SAMPLE_RATE);
    uint32_t phase = 0;
    const int chunks = PLAY_SECONDS * SAMPLE_RATE / CHUNK_FRAMES;

    ESP_LOGI(TAG, ">>> playing %d Hz for %d s", TONE_HZ, PLAY_SECONDS);
    size_t total = 0;
    for (int i = 0; i < chunks; ++i) {
        fill_tone(s_tone, CHUNK_FRAMES, phase_step, &phase);
        size_t written = 0;
        ret = bsp_audio_play_write(audio, s_tone, sizeof(s_tone), &written, IO_TIMEOUT_MS);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "play_write: %s", esp_err_to_name(ret));
            break;
        }
        total += written;
    }
    ESP_LOGI(TAG, "wrote %u bytes", (unsigned)total);

    (void)bsp_audio_play_stop(audio);
    (void)bsp_audio_close(audio);
}

// ---- 2. 录音 ----
static void demo_record(void)
{
    bsp_audio_desc_t const *desc = bsp_audio_get_desc();
    if (!desc->has_record) {
        ESP_LOGI(TAG, "this board has no record path");
        return;
    }

    bsp_audio_config_t cfg = bsp_audio_default_config();
    cfg.sample_rate = SAMPLE_RATE;
    // 立体声: MIC1 + MIC2, 每帧 2 个 16-bit 样本.
    cfg.record_channel_mask = BSP_AUDIO_RECORD_CH_MIC1 | BSP_AUDIO_RECORD_CH_MIC2;

    bsp_audio_handle_t audio = NULL;
    esp_err_t ret = bsp_audio_open(&cfg, &audio);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "record open failed: %s", esp_err_to_name(ret));
        return;
    }

    ret = bsp_audio_record_start(audio);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "record_start failed: %s", esp_err_to_name(ret));
        (void)bsp_audio_close(audio);
        return;
    }

    ESP_LOGI(TAG, ">>> recording %d s, peaks per chunk:", PLAY_SECONDS);
    int16_t frames[CHUNK_FRAMES * 2];
    const int chunks = PLAY_SECONDS * SAMPLE_RATE / CHUNK_FRAMES;
    for (int i = 0; i < chunks; ++i) {
        size_t got = 0;
        ret = bsp_audio_record_read(audio, frames, sizeof(frames), &got, IO_TIMEOUT_MS);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "record_read: %s", esp_err_to_name(ret));
            break;
        }
        // 每帧 2 个样本, 取左右声道各自的绝对值峰值.
        int peak_l = 0;
        int peak_r = 0;
        const size_t count = got / sizeof(int16_t);
        for (size_t k = 0; k + 1 < count; k += 2) {
            const int l = frames[k] < 0 ? -frames[k] : frames[k];
            const int r = frames[k + 1] < 0 ? -frames[k + 1] : frames[k + 1];
            if (l > peak_l) {
                peak_l = l;
            }
            if (r > peak_r) {
                peak_r = r;
            }
        }
        ESP_LOGI(TAG, "  chunk %2d: %u bytes, peak L=%d R=%d", i, (unsigned)got, peak_l, peak_r);
    }

    (void)bsp_audio_record_stop(audio);
    (void)bsp_audio_close(audio);
}

// ---- 3. full-duplex ----
static void demo_full_duplex(void)
{
    bsp_audio_desc_t const *desc = bsp_audio_get_desc();
    if (!desc->supports_full_duplex) {
        ESP_LOGI(TAG, "full-duplex is not enabled on this board (supports_full_duplex=false)");
        return;
    }

    bsp_audio_config_t cfg = bsp_audio_default_config();
    cfg.sample_rate = SAMPLE_RATE;
    cfg.record_channel_mask = BSP_AUDIO_RECORD_CH_MIC1 | BSP_AUDIO_RECORD_CH_MIC2;

    bsp_audio_handle_t audio = NULL;
    if (bsp_audio_open(&cfg, &audio) != ESP_OK) {
        ESP_LOGE(TAG, "full-duplex open failed");
        return;
    }

    esp_err_t ret = bsp_audio_play_start(audio);
    if (ret == ESP_OK) {
        ret = bsp_audio_record_start(audio);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "full-duplex start failed: %s", esp_err_to_name(ret));
        (void)bsp_audio_play_stop(audio);
        (void)bsp_audio_close(audio);
        return;
    }
    ESP_LOGI(TAG, ">>> playing and recording at the same time for %d s", PLAY_SECONDS);

    const uint32_t phase_step = (uint32_t)((uint64_t)TONE_HZ * 65536u / SAMPLE_RATE);
    uint32_t phase = 0;
    int16_t rec[CHUNK_FRAMES * 2];
    const int chunks = PLAY_SECONDS * SAMPLE_RATE / CHUNK_FRAMES;
    for (int i = 0; i < chunks; ++i) {
        fill_tone(s_tone, CHUNK_FRAMES, phase_step, &phase);
        size_t written = 0;
        size_t got = 0;
        // 播放和录音可以在两个不同的 task 里同时驱动; 这里顺序做, 语义等价.
        ret = bsp_audio_play_write(audio, s_tone, sizeof(s_tone), &written, IO_TIMEOUT_MS);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "full-duplex play_write: %s", esp_err_to_name(ret));
            break;
        }
        ret = bsp_audio_record_read(audio, rec, sizeof(rec), &got, IO_TIMEOUT_MS);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "full-duplex record_read: %s", esp_err_to_name(ret));
            break;
        }
    }

    (void)bsp_audio_record_stop(audio);
    (void)bsp_audio_play_stop(audio);
    (void)bsp_audio_close(audio);
}

void app_main(void)
{
    bsp_audio_desc_t const *desc = bsp_audio_get_desc();
    if (desc == NULL || !desc->present) {
        ESP_LOGI(TAG, "no audio on this board");
        return;
    }

    ESP_LOGI(TAG, "audio: rate %u..%u Hz, playback=%d record=%d loopback=%d full_duplex=%d",
             (unsigned)desc->sample_rate_min, (unsigned)desc->sample_rate_max,
             desc->has_playback, desc->has_record, desc->has_loopback,
             desc->supports_full_duplex);

    demo_playback();
    demo_record();
    demo_full_duplex();

    ESP_LOGI(TAG, "done");
}
