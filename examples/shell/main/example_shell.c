// example: shell —— 一个跑在串口上的调试 REPL.
//
// 演示: 起一个交互式 shell, 注册 bsp 命令表, 然后让 repl 接管串口.
// 启动后在监视器里敲 `help` 就能看到所有命令.
//
// shell 不是 BSP 的一部分 (`components/bsp` 不依赖它), 它是可选的调试组件.
// 它的定位是给人手工调试用: 读寄存器、查 desc、看总线, 不承担任何验收判据.

#include <stdbool.h>

#include "bsp_board.h"
#include "esp_err.h"
#include "esp_log.h"
#include "shell.h"

static const char *TAG = "example_shell";
static shell_cfg_t s_cfg;

void app_main(void)
{
    const bsp_board_info_t *board = bsp_board_get_info();
    ESP_LOGI(TAG, "board: %s", board != NULL ? board->name : "unknown");

    // 把可挂载点登记进去, repl 里的 `cd /sdcard` 才能用.
    // 这一步要在 shell_init() 之前做完.
    const esp_err_t mount_ret = shell_mount_add("/sdcard");
    ESP_LOGI(TAG, "mount table: %s", esp_err_to_name(mount_ret));

    // enable_bsp_commands 打开后, `bsp_info` / `i2c_scan` / `gnss read` 等
    // 调试命令才可用. 这些命令实现在 components/shell/src/ 下.
    s_cfg = shell_default_config();
    s_cfg.initial_path = "/";
    s_cfg.enable_bsp_commands = true;

    const esp_err_t ret = shell_init(&s_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "shell init failed: %s", esp_err_to_name(ret));
        return;
    }

    // shell_init 之后 repl 在自己的 task 里跑, app_main 可以直接返回.
    ESP_LOGI(TAG, "shell is running. Try: help, bsp_info, i2c_scan");
}
