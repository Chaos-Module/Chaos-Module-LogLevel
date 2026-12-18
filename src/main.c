/* SPDX-License-Identifier: Apache-2.0 */
#include "cube_log_mask.h"

static const cube_host_v1 *host;
static const char *notice;
static const char *const levels[] = {
    "EMERG", "ALERT", "CRITICAL", "ERROR", "WARNING", "NOTICE", "INFO", "DEBUG"
};
enum { ONLY_EMERG = 9, DISABLE_ALL };

static const cube_settings_host_v1 *settings(void) {
    return (const void *)host;
}

static int system_mask(int value) {
    return cube_log_mask(host)->log_mask(host->owner, value);
}

static int32_t activate(const cube_host_v1 *h) {
    if (!cube_log_mask(h) || !h->redraw) return -71;
    host = h;
    if (!settings()->read_config || !settings()->write_config || system_mask(-1) < 0) {
        host = NULL;
        return -13;
    }
    notice = NULL;
    uint8_t r[6];
    int n = settings()->read_config(h->owner, r, sizeof r);
    if (n == -2) n = cube_previous(h, r, sizeof r);
    if (n == -2) return 0;
    if (n != 6 || r[0]!='L' || r[1]!='O' || r[2]!='G' || r[3]!='1' ||
        (r[4] ^ r[5]) != 255) {
        notice = "配置无效，保留系统设置";
    } else if (system_mask(r[4]) != r[4]) {
        notice = "恢复失败";
    }
    return 0;
}

static int32_t deactivate(void) {
    host = NULL;
    return 0;
}

static const char *title(uint32_t page) { return page ? NULL : "日志级别"; }

static int32_t render(uint32_t page, const cube_ui_v1 *ui) {
    if (!host || page || cube_layout(ui, host->owner, 2, 2)) return -22;
    int mask = system_mask(-1);
    if (mask < 0) {
        ui->row(ui->parent, "读取失败", NULL, 0, CUBE_ROW_INFO);
        return 0;
    }
    if (notice) ui->row(ui->parent, notice, NULL, 0, CUBE_ROW_INFO | CUBE_ROW_WRAP);
    for (unsigned i = 0; i < 8; ++i)
        ui->row(ui->parent, levels[i], NULL, i+1,
                CUBE_ROW_SWITCH | ((mask & (1u << i)) ? CUBE_ROW_CHECKED : 0));
    ui->row(ui->parent, "仅开启 EMERG", NULL, ONLY_EMERG, CUBE_ROW_LINK);
    ui->row(ui->parent, "全部关闭", NULL, DISABLE_ALL, CUBE_ROW_LINK);
    return 0;
}

static int32_t event(uint32_t page, uint32_t action) {
    if (!host || page || !action || action > DISABLE_ALL) return -22;
    int current = system_mask(-1);
    notice = "设置失败";
    if (current >= 0) {
        uint8_t next = action <= 8 ? current ^ (1u << (action-1)) : action == ONLY_EMERG;
        if (system_mask(next) == next) {
            uint8_t record[] = {'L','O','G','1',next,(uint8_t)~next};
            notice = settings()->write_config(host->owner, record, sizeof record)
                ? "保存失败，仅本次生效" : NULL;
        }
    }
    host->redraw(host->owner);
    return 0;
}

const cube_plugin_v1 cube_plugin = {
    sizeof(cube_plugin_v1), CUBE_DESCRIPTOR_MAGIC, 1, "log_level", 1,
    activate, deactivate, title, render, event
};
