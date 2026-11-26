# IPGUI 移植手册

本文只讲三件事：**拷贝哪些文件、自己写哪几个平台函数、程序怎么启动。** 路径都相对于仓库的 `ESDBox_IPGUI/` 目录。

## 1. 一句话结论

- 把下面的核心目录拷进你的工程（见第 2 节）。
- 不要拷 `port/sdl`、`port/arm`、`widget`、`apps`、`tests`、`tools`、`docs` 和 `一些辅助开发文件`（见第 3 节）。
- 自己写 3 个平台函数：屏幕画像素的 `fill_region`、读输入的 `input_src_event_read_cb`、以及一个 1 ms 时基（见第 4 节）。

## 2. 拷这些目录（核心，全平台通用）

按目录整体拷贝即可，内部不要漏 `.h`。下面「核心」部分基本是一体的，缺一个就链接不过，所以建议整体拷。

| 拷贝 | 目录 |
| --- | --- |
| 公共头文件 | `Include/` |
| 基础库（内存、时间、队列、容器、调试） | `base/` |
| 屏幕与输入抽象 | `al/hal/`、`al/vfs/` |
| 图形、图像、控件、动画核心 | `core/` |
| 内置控件（按钮、开关、进度条等） | `builtin_widget/`（可选，见下） |
| 字体 | `font/`（可选，按需选字号的 `.c`） |

几点注意：

- `core/` 里的 `decoder/material/`、`decoder/图片编解码/` 是测试图片和 PDF 资料，不是源码，别加。
- `core/image/decoder/png/`、`core/image/decoder/jpeg/` 是可选的 PNG/JPEG 解码器，不用就不拷、不加进编译。
- `core/ipml/` 是未启用的加载器，当前工程没编译它，先不管。
- `builtin_widget/` 不用内置控件可以不拷；用了就整体拷 `builtin_widget/src/*.c` 和 `builtin_widget/inc/*.h`。
- `font/` 每个字号是一个独立 `.c`（如 `open_sans_16px.c`），全拷会占很多 flash。只拷你实际用到的字号 `.c` 加对应 `.h`。

## 3. 不要拷这些

| 目录/文件 | 原因 |
| --- | --- |
| `port/sdl/` | 桌面 SDL 驱动和 SDL 库，只用于 PC 运行 |
| `port/arm/` | F1C100S / i.MX6ULL / STM32F4 的特定芯片代码，不是通用 ARM 层 |
| `port/ipgui_usr_putchar.c` | 把调试输出重定向到 Windows 控制台，嵌入式自己写 |
| `widget/` | 电摩演示页面，是应用不是库 |
| `apps/` | 桌面示例应用（spectrum 等） |
| `tests/`、`tools/`、`docs/`、`一些辅助开发文件/` | 测试、可视化工具、文档、开发笔记 |
| 仓库根目录 `main.c` | 本仓库的桌面主程序，不是库入口 |

`port/sdl/sdl_draw.c` 和 `port/sdl/sdl_input_event.c` 可以作为「屏幕驱动和输入回调怎么写」的参考，但不要把它编进 MCU 工程。

## 4. 自己必须写的 3 个东西

建一个自己的目录，例如 `port/my_board/`。屏幕初始化和触摸芯片初始化继续用你的 BSP。

### 4.1 屏幕输出：`fill_region`

IPGUI 通过 `ipgui_scr_drv_t` 里的回调把画面交给你：

```c
#include "ipgui_screen.h"

static void my_fill_region(
    ipgui_scr_t *scr,
    ipgui_coord_t x1, ipgui_coord_t y1,
    ipgui_coord_t x2, ipgui_coord_t y2,
    u8_t *pixels, s32_t stride)
{
    /* 把 (x1,y1)-(x2,y2) 的像素写到你的 LCD 帧缓冲或 LCD/DMA 驱动。 */
    /* stride 是每行字节数，不是像素数。 */
}

static void my_flush(ipgui_scr_t *scr)
{
    /* 等待 DMA 完成 / 提交显示；同步显示可为空。 */
}

static ipgui_scr_drv_t my_drv = {
    .pri_data    = &my_display_ctx,   /* 你的私有状态 */
    .xreso       = 480,
    .yreso       = 272,
    .put_pixel   = 0,                 /* 可为空 */
    .fill_region = my_fill_region,
    .flush       = my_flush,
};
```

约定：

- `x1/y1/x2/y2` 是屏幕坐标，**含最后一行/列**。
- `pixels` 的像素格式 = 你调 `ipgui_scr_create_pfb()` 时选的格式，写屏前要确认 RGB/BGR、字节序和面板一致。
- `stride` 是输入缓冲区每行字节数，不等于整屏行宽，逐行按 stride 拷贝。

### 4.2 输入：`input_src_event_read_cb`

实现 `ipgui_input_src_t` 的读回调，把触摸/按键变成 `ipgui_input_src_evt_t`：

```c
#include "ipgui_input_src.h"

static ipgui_err_t my_input_read(void *priv, ipgui_input_src_evt_t *evt)
{
    /* 有事件：填 evt 并返回 IPGUI_ERR_READ_INPUT_SRC_EVT_OK
       没事件：返回 IPGUI_ERR_READ_INPUT_SRC_EVT_ERR */
    if (没有新事件) return IPGUI_ERR_READ_INPUT_SRC_EVT_ERR;

    evt->input_src_id = 已注册的输入源ID;   /* 用注册函数返回值，不要写死 */
    evt->input_src_evt = 按下 ? IPGUI_INPUT_SRC_EVENT_POINTER_PRESS
                              : IPGUI_INPUT_SRC_EVENT_POINTER_RELEASE;
    evt->evt_info.pointer_pos.x = 屏坐标x;
    evt->evt_info.pointer_pos.y = 屏坐标y;
    evt->evt_tick = ipgui_tick_now();
    return IPGUI_ERR_READ_INPUT_SRC_EVT_OK;
}
```

触摸坐标要换算成 IPGUI 屏幕坐标（方向和缩放）。按键用 `KEY_DOWN`/`KEY_UP`，填 `evt_info.key_code.code`。

### 4.3 1 ms 时基

`ipgui_tick_inc()` 每调一次，IPGUI 时间 +1 ms。用硬件 1 ms 定时器或 OS 定时任务定期调；系统 tick 不是 1 ms 时，按实际经过毫秒累计后再调。**不要在主循环每帧无条件调一次**，否则动画会随帧率变快变慢。

## 5. 启动顺序（照抄骨架）

对象要常驻（全局或静态），别放栈上。

```c
#include "ipgui_core.h"
#include "ipgui_screen.h"
#include "ipgui_input_dispatcher.h"

ipgui_scr_t screen;
ipgui_input_dispatcher_t dispatcher;
ipgui_input_src_t input_src;
u8_t pfb[480 * 272 * 2];   /* 示例1：全屏，可按 RAM 调小 */
// static u8_t pfb[480 * 2];         /* 示例2：一行 */
// static u8_t pfb[2];               /* 示例3：单个像素 */
void ui_start(void)
{
    if (ipgui_init() != IPGUI_ERR_OK) { 
        /* error handler */
        return -1;
    }

    if (ipgui_screen_init(&screen, &my_drv) != IPGUI_ERR_OK) { 
        /* error handler */
        return -1;
    }

    if (ipgui_scr_create_pfb(&screen, pfb, sizeof(pfb), PIX_FMT_RGB565)
        != IPGUI_ERR_OK) {
        /* error handler */
        return -1;
    }

    ipgui_input_dispatcher_init(&dispatcher);

    input_src.priv_data = 0;
    input_src.input_src_event_read_cb = my_input_read;

    ipgui_input_src_id_t sid = ipgui_dispatcher_register_input_src(&dispatcher, &input_src);
    if (sid == -1) {
        /* error handler */
        return -1;
    }
    ipgui_scr_id_t did = ipgui_dispatcher_register_screen(&dispatcher, &screen);
        if (sid == -1) {
        /* error handler */
        return -1;
    }

    ipgui_bind_input_src_with_screen(&dispatcher, sid, did);

    return 0;
}


    // for (;;) {
    //     ipgui_input_src_evt_t evt;
    //     while (input_src.input_src_event_read_cb(input_src.priv_data, &evt)
    //            == IPGUI_ERR_READ_INPUT_SRC_EVT_OK) {
    //         if (ipgui_norm_queue_post(&dispatcher.evt_queue, &evt, sizeof(evt))
    //             != IPGUI_ERR_OK) { /* 队列满，按产品策略处理 */ }
    //     }
    //     ipgui_dispatch_input_event(&dispatcher);
    //     ipgui_anim_update_all();
    //     ipgui_screen_render(&screen);
    //     /* OS 下在此 sleep/让出 CPU，裸机下由主循环自然循环 */
    // }
```

PFB 缓冲越小越省 RAM，但单次能画的矩形越小、`fill_region` 调用次数越多。`ipgui_scr_create_pfb` 支持 RGB565 / BGR565 / RGB888 / BGR888 / RGBA8888 / BGRA8888；RGB888/BGR888 当前仍按每像素 4 字节算，别拿「宽 × 3」算缓冲大小。ARGB8888 / ABGR8888 枚举存在但该函数不支持。

## 6. 改配置：只改 `Include/ipgui_conf.h`

- `IPGUI_SMEM_SIZE`：默认 6 MiB，MCU RAM 不够必须调小，并确认控件/图片峰值内存够用。
- `IPGUI_USE_FILESYSTEM`：默认开。没有文件系统就关；要读图片文件就保持开并自己实现文件系统适配（把宏伪装成 Windows/Linux 不等于移植完成）。
- `INPUT_SRC_MAX`、`SCREEN_MAX`、`SCREEN_PAGE_MAX`、`EVENT_POOL_SIZE`：按产品需要改。

所有 `.c` 必须用同一份配置，别在单个源文件里另设这些宏。

## 7. 编译设置

- 把第 2 节的 `.c` 加进工程，`inc/` 和各模块目录加进 include path。
- 加上你自己的 `port/my_board/` 和 BSP/LCD/触摸驱动。
- 想看日志，在自己平台文件里提供 `void ipgui_putck(char c)`，把字符发到 UART。
- 别把 `port/sdl`、SDL2 库或根目录 `main.c` 加进 MCU 工程。

## 8. 移植完逐项自检

- 工程里有第 2 节的核心源码，没有 SDL 和别的芯片驱动。
- `ipgui_init`、`ipgui_screen_init`、`ipgui_scr_create_pfb`、输入注册/绑定的返回值都检查了。
- 屏幕能显示纯色块，红/绿/蓝颜色和 RGB/BGR 顺序正确。
- 画一个非全屏矩形不错行（`stride` 按字节处理）。
- 触摸按下/移动/抬起都点中正确控件，坐标方向、缩放正确。
- 系统忙闲变化时动画速度不变（确认 tick 是每毫秒一次）。
- 开/关文件系统配置都能编过，内存占用符合预算。
