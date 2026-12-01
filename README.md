# AIWatch 智能手表项目

AIWatch 是一个基于嵌入式 Linux 的智能手表原型。首版聚焦时间显示、基础交互和日常活动记录，并验证佩戴体验、操作流畅度和续航表现。

## 当前进度（2026-12-01）

- 在香橙派 3B 上用 CMake 构建了命令行时钟，并验证了 GDB 断点和 VS Code F5 调试。
- 接通微雪 1.69 英寸触摸 LCD，通过 SPI3 初始化屏幕并成功显示绿色首帧。
- 接入 LVGL 9.6.0，在 240×280 的屏幕上显示日期和时分秒，表盘每秒更新一次。
- 已验证北京时间显示和临时 systemd 服务后台运行。该服务可以在断开 SSH 后继续运行。
- 触摸排线已接到 I²C2，下一阶段接入触摸坐标和 LVGL 点击事件。

## 开发环境

| 项目 | 当前配置 |
| --- | --- |
| 开发板 | Orange Pi 3B，ARM64 |
| 操作系统 | Ubuntu Linux |
| 屏幕 | Waveshare 1.69inch Touch LCD Module，240×280，ST7789V2 |
| 显示接口 | SPI3 CS0，使用 `/dev/spidev3.0` |
| 构建 | GCC、G++、Make、CMake 3.21 或更新版本 |
| 应用依赖 | LVGL 9.6.0 由 CMake 下载，GPIO 通过板端 wiringOP 控制 |
| 开发方式 | VS Code Remote SSH，在香橙派上构建和运行 |

屏幕模块的显示走 SPI，触摸走 I²C。[微雪模块接口说明](https://docs.waveshare.net/1.69inch_Touch_LCD_Module/)

## 硬件接线

以下数字为香橙派 40 针排针的物理脚号。断电接线，模块使用 **3.3 V** 供电。[香橙派 3B 排针定义](https://orangepi.net/wp-content/uploads/2024/11/OrangePi_3B_RK3566_user-manual_v1.6.pdf#page=204)

| 屏幕引脚 | 香橙派物理脚号 | 用途 |
| --- | ---: | --- |
| `VCC` | 1 | 3.3 V |
| `GND` | 6 | 地 |
| `LCD_DIN` | 19 | SPI3 MOSI |
| `LCD_CLK` | 23 | SPI3 时钟 |
| `LCD_CS` | 24 | SPI3 CS0 |
| `LCD_DC` | 18 | 数据与命令切换 |
| `LCD_RST` | 13 | 屏幕复位 |
| `LCD_BL` | 12 | 背光 |
| `TP_SDA` | 3 | I²C2 SDA |
| `TP_SCL` | 5 | I²C2 SCL |
| `TP_RST` | 11 | 触摸复位 |
| `TP_IRQ` | 36 | 触摸中断 |

在香橙派官方 Ubuntu 镜像上，可通过 `sudo orangepi-config` 的 **System → Hardware** 启用 `spi3-m0-cs0-spidev`。保存并重启后，显示程序使用 `/dev/spidev3.0`。[香橙派 SPI3 配置说明](https://orangepi.net/wp-content/uploads/2024/11/OrangePi_3B_RK3566_user-manual_v1.6.pdf#page=210)

## 构建和运行

在香橙派的项目根目录执行以下命令。需要预先安装 wiringOP 的头文件和库，链接时库名为 `wiringPi`。首次配置需要联网下载 LVGL。

```bash
cmake -S . -B build/cmake-debug -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug &&
cmake --build build/cmake-debug --target aiwatch_ui --parallel 2 &&
sudo env TZ=Asia/Shanghai ./build/cmake-debug/aiwatch_ui
```

`aiwatch_ui` 在屏幕上显示日期和 `HH:MM:SS`，每秒读取一次系统时间。`TZ=Asia/Shanghai` 指定北京时间。按 **Ctrl+C** 退出，程序会关闭背光。

需要关闭远程终端后继续显示时，先结束前台实例，再从项目根目录启动临时服务：

```bash
sudo systemd-run --unit=aiwatch-ui --collect --setenv=TZ=Asia/Shanghai \
    "$PWD/build/cmake-debug/aiwatch_ui"
```

用 `sudo systemctl stop aiwatch-ui` 停止表盘。临时服务在开发板重启后需要重新启动。

`aiwatch` 是单独的命令行时钟目标，便于练习 CMake 和 GDB。VS Code 的 **AIWatch (GDB)** 配置会先执行构建任务，再调试该命令行程序。

## 项目结构

| 路径 | 内容 |
| --- | --- |
| `src/main.c` | 命令行时钟 |
| `src/watchface.c` | LVGL 表盘、时间更新和主循环 |
| `src/lcd.c`、`src/lcd.h` | LCD 复位、背光控制和 SPI 区域刷新 |
| `examples/lcd_first_frame.c` | 独立的绿色首帧示例 |
| `lv_conf.h` | LVGL 像素格式和字体配置 |
| `CMakeLists.txt` | 构建目标与 LVGL 依赖 |
| `.vscode/launch.json`、`.vscode/tasks.json` | VS Code 调试和构建任务 |

## 开发计划

1. **基础交互**：接入 I²C2 触摸坐标和 LVGL 点击事件，实现页面切换与返回。
2. **表盘与设置**：支持电量显示、亮屏与休眠、时间校准和亮度调整。
3. **活动记录**：接入传感器，记录并显示当日步数，验证日常走动和静止场景下的计步表现。
4. **原型验证**：记录典型使用场景下的操作体验、功耗和续航。

心率监测、手机同步、消息提醒和 AI 助手将结合原型验证结果分阶段推进。
