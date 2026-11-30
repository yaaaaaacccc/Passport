#include "serial_console.h"

#include "blufi_prov.h"
#include "wifi_sta.h"

#include "esp_console.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "console";

static void join_from(int argc, char **argv, int from, char *out, size_t n) {
    if (!out || n == 0) return;
    out[0] = '\0';
    size_t used = 0;
    for (int i = from; i < argc; i++) {
        int wrote = snprintf(out + used, n - used, "%s%s", (i == from) ? "" : " ", argv[i]);
        if (wrote < 0 || (size_t)wrote >= n - used) {
            out[n - 1] = '\0';
            return;
        }
        used += (size_t)wrote;
    }
}

static int cmd_help(int argc, char **argv) {
    (void)argc;
    (void)argv;
    printf("无尽公路 串口命令\n");
    printf("  help                         显示本帮助\n");
    printf("  wifi <ssid> <password>       保存并连接。密码不回显，含空格请加引号\n");
    printf("  wifi_ssid                    查看已存 SSID\n");
    printf("  wifi_ssid <ssid>             只修改 SSID\n");
    printf("  wifi_pass                    查看是否已存密码（不显示内容）\n");
    printf("  wifi_pass <password>         只修改密码，不回显\n");
    printf("  wifi_clear                   清除凭据并断开\n");
    printf("  prov                         开始 BLUFI，广播 %s\n", blufi_device_name());
    printf("游戏不依赖网络。官方 App / 小程序绑定不可用。\n");
    return 0;
}

static int cmd_wifi(int argc, char **argv) {
    if (argc < 2) {
        printf("用法: wifi <ssid> <password>\n");
        return 1;
    }
    char pass[65];
    join_from(argc, argv, 2, pass, sizeof(pass));
    esp_err_t err = wifi_connect_sta(argv[1], pass);
    memset(pass, 0, sizeof(pass));
    if (err != ESP_OK) {
        printf("连接失败: %s\n", esp_err_to_name(err));
        return 1;
    }
    printf("正在连接。密码已保存，不会打印。\n");
    return 0;
}

static int cmd_wifi_ssid(int argc, char **argv) {
    if (argc < 2) {
        char ssid[33];
        wifi_copy_ssid(ssid, sizeof(ssid));
        printf("SSID: %s\n", ssid[0] ? ssid : "(空)");
        return 0;
    }
    char ssid[33];
    join_from(argc, argv, 1, ssid, sizeof(ssid));
    esp_err_t err = wifi_set_ssid_only(ssid);
    if (err != ESP_OK) {
        printf("设置 SSID 失败: %s\n", esp_err_to_name(err));
        return 1;
    }
    printf("SSID 已更新。\n");
    return 0;
}

static int cmd_wifi_pass(int argc, char **argv) {
    if (argc < 2) {
        printf("密码: %s\n", wifi_has_password() ? "已保存" : "空");
        return 0;
    }
    char pass[65];
    join_from(argc, argv, 1, pass, sizeof(pass));
    esp_err_t err = wifi_set_pass_only(pass);
    memset(pass, 0, sizeof(pass));
    if (err != ESP_OK) {
        printf("设置密码失败: %s\n", esp_err_to_name(err));
        return 1;
    }
    printf("密码已更新，不回显。\n");
    return 0;
}

static int cmd_wifi_clear(int argc, char **argv) {
    (void)argc;
    (void)argv;
    wifi_clear_credentials();
    printf("凭据已清除。\n");
    return 0;
}

static int cmd_prov(int argc, char **argv) {
    (void)argc;
    (void)argv;
    esp_err_t err = blufi_prov_start();
    if (err != ESP_OK) {
        printf("BLUFI 启动失败: %s\n", esp_err_to_name(err));
        printf("游戏仍可离线进行。\n");
        return 1;
    }
    printf("BLUFI 广播名: %s\n", blufi_device_name());
    printf("可用 EspBlufi 或 ESP Config 配网。这不是官方账号绑定。\n");
    return 0;
}

static void add_cmd(const char *name, const char *hint, esp_console_cmd_func_t fn) {
    const esp_console_cmd_t cmd = {.command = name, .help = hint, .func = fn};
    esp_console_cmd_register(&cmd);
}

void serial_console_start(void) {
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_cfg.prompt = "ontime> ";
    repl_cfg.max_cmdline_length = 160;
    esp_console_dev_usb_serial_jtag_config_t hw = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    esp_err_t err = esp_console_new_repl_usb_serial_jtag(&hw, &repl_cfg, &repl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "串口命令行未启动: %s", esp_err_to_name(err));
        return;
    }
    add_cmd("help", "显示命令", cmd_help);
    add_cmd("wifi", "wifi <ssid> <password>", cmd_wifi);
    add_cmd("wifi_ssid", "查看或设置 SSID", cmd_wifi_ssid);
    add_cmd("wifi_pass", "查看是否已存密码，或设置密码", cmd_wifi_pass);
    add_cmd("wifi_clear", "清除 Wi-Fi 凭据", cmd_wifi_clear);
    add_cmd("prov", "启动 BLUFI 配网", cmd_prov);
    err = esp_console_start_repl(repl);
    if (err != ESP_OK) ESP_LOGE(TAG, "REPL 启动失败: %s", esp_err_to_name(err));
    else ESP_LOGI(TAG, "串口已就绪，输入 help");
}
