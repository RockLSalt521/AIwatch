AIWatch 是运行在 Orange Pi 3B 上的智能手表原型，使用 LVGL 绘制表盘和应用界面。当前版本支持自动校时、触摸应用菜单、可调熄屏时长和倒计时。

## 当前进度（2026-12-02）

- **表盘**。显示北京时间的日期和时分秒，每秒重新读取 Linux 系统时间。
- **开机校时**。联网启动后由 Chrony 同步系统时间，同步成功后自动启动表盘并亮屏。
- **Apps 菜单**。表盘底部的 **Apps** 打开应用菜单。第一页包含 **Info** 和 **Settings**，第二页包含 **Timer**。左右滑动后停在整页，页码随位置更新。轻点图标打开应用，按 **Back** 返回原来的菜单页。
- **Settings**。可选择 15、30 或 60 秒熄屏时长，点选后立即生效。程序每次启动时默认 30 秒。熄屏后的第一次触摸只唤醒背光，松手后的下一次点击才操作界面。
- **Timer**。提供 1 分钟倒计时，支持 **Start**、**Pause**、**Resume** 和 **Reset**。返回 Apps 菜单后仍会继续计时。归零后显示 `00:00`，可以重新开始。
- **实机验证**。已在 Orange Pi 3B 上完成前台功能回归，并将新版本安装到开机服务。断电重启后，自动校时、应用导航、Timer、熄屏和唤醒均通过验证。

## 开发环境

| 项目 | 当前配置 |
|---|---|
| 开发板 | Orange Pi 3B，ARM64 |
| 操作系统 | Ubuntu Linux |
| 屏幕 | Waveshare 1.69inch Touch LCD Module，240×280，ST7789V2 |
| 显示接口 | SPI3 CS0，设备 `/dev/spidev3.0` |
| 触摸接口 | I²C2，设备 `/dev/i2c-2`，控制器地址 `0x15` |
| 构建 | GCC、G++、Make、CMake 3.21 或更新版本 |
| 依赖 | LVGL 9.6.0、板端 wiringOP |
| 开发方式 | VS Code Remote SSH，在香橙派上构建和测试 |

## 硬件接线

下表使用香橙派 40 针排针的**物理脚号**。断电后接线，模块使用 3.3 V 供电。 [微雪模块说明](https://docs.waveshare.net/1.69inch_Touch_LCD_Module/)

| 屏幕信号 | 物理脚号 | 用途 |
|---|---:|---|
| `VCC` | 1 | 3.3 V 电源 |
| `GND` | 6 | 地 |
| `LCD_DIN` | 19 | SPI3 MOSI |
| `LCD_SCK` | 23 | SPI3 时钟 |
| `LCD_CS` | 24 | SPI3 CS0 |
| `LCD_DC` | 18 | 数据和命令切换 |
| `LCD_RST` | 13 | LCD 复位 |
| `LCD_BL` | 12 | 背光 |
| `TP_SDA` | 3 | I²C2 数据 |
| `TP_SCL` | 5 | I²C2 时钟 |
| `TP_RST` | 11 | 触摸复位 |
| `TP_IRQ` | 36 | 触摸中断 |

运行 `sudo orangepi-config`，进入 **System → Hardware**，勾选 `spi3-m0-cs0-spidev` 和 `i2c2-m1`。保存并重启后检查两个设备：

```bash
ls -l /dev/spidev3.0 /dev/i2c-2
```

## 构建和前台测试

在香橙派的项目根目录执行。首次配置需要联网下载 LVGL，板上需提前安装 wiringOP 的头文件和库。

```bash
cmake -S . -B build/cmake-debug -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/cmake-debug --target aiwatch_ui --parallel 2
```

如果开机表盘服务正在运行，先停止服务，再启动前台测试版，以免两个进程同时访问屏幕。

```bash
sudo systemctl stop aiwatch-ui.service
sudo env TZ=Asia/Shanghai ./build/cmake-debug/aiwatch_ui
```

按 **Ctrl+C** 退出前台版本。已部署开机服务的设备可运行 `sudo systemctl start aiwatch-ui.service` 恢复后台表盘。

## 开机运行与自动校时

当前原型没有 RTC 备用电池，完全断电后使用 Chrony 获取正确的系统时间。香橙派启动时需要能访问校时服务器。等待同步期间屏幕熄灭，校时成功后自动亮屏。

### 首次安装

系统需已安装 Chrony。编译成功后安装程序，再创建开机服务：

```bash
sudo install -m 0755 build/cmake-debug/aiwatch_ui /usr/local/bin/aiwatch_ui
sudo systemctl edit --force --full aiwatch-ui.service
```

在编辑器中填入以下服务配置并保存：

```ini
[Unit]
Description=AIWatch LCD watch face
Wants=chrony.service
After=chrony.service
StartLimitIntervalSec=0

[Service]
Type=exec
Environment=TZ=Asia/Shanghai
ExecStartPre=/usr/bin/chronyc waitsync 30 1 0 1
ExecStart=/usr/local/bin/aiwatch_ui
Restart=on-failure
RestartSec=3s

[Install]
WantedBy=multi-user.target
```

启用开机服务：

```bash
sudo systemctl enable --now aiwatch-ui.service
```

### 更新已部署的程序

已配置开机服务的设备，在源码更新并重新编译后，只需替换程序并重启服务：

```bash
sudo install -m 0755 build/cmake-debug/aiwatch_ui /usr/local/bin/aiwatch_ui.new &&
sudo mv -f /usr/local/bin/aiwatch_ui.new /usr/local/bin/aiwatch_ui &&
sudo systemctl restart aiwatch-ui.service
```

可用 `chronyc tracking` 查看同步状态，用 `systemctl status aiwatch-ui.service --no-pager` 查看表盘服务状态。

## 实机验收

1. 保持网络可用，正常关机后断开电源，再重新上电。确认表盘在校时后自动亮起，显示正确的北京时间并持续走秒。
2. 打开 **Apps → Info**，确认设备信息正常。返回 Apps 后，从图标上横滑，确认只翻页，页码随翻页更新。
3. 在第二页打开 **Timer**。验证开始、暂停、继续和重置。计时中返回 Apps，确认菜单仍在第 2 页。等几秒重新进入 Timer，确认剩余时间已减少。
4. 在 **Settings** 中依次选 15、30、60 秒。每次选中后从松手开始计时，确认背光在相应时长后关闭。首次触摸应只唤醒，并恢复熄屏前的页面。
5. 从 Apps 返回表盘，确认显示当前时间，秒数继续更新。

## 项目结构

| 路径 | 内容 |
|---|---|
| `src/main.c` | 独立的命令行时钟 |
| `src/watchface.c` | LVGL 表盘、触摸与唤醒、Apps 翻页、熄屏设置和倒计时 |
| `src/lcd.c`、`src/lcd.h` | LCD 初始化、SPI 刷屏和背光控制 |
| `examples/lcd_first_frame.c` | LCD 绿色首帧示例 |
| `lv_conf.h` | LVGL 像素格式和字体配置 |
| `CMakeLists.txt` | 构建目标与 LVGL 依赖 |

## 已知问题与后续优化

应用菜单滑动时仍有轻微卡顿。当前 LCD SPI 请求频率为 32 MHz，图标采用小圆底，主循环根据 LVGL 的定时器安排等待。实机对比中，滑动跟手感有所改善，图标错层也有所减轻。

后续优化将先测量 `flush_display()` 耗时、每次刷新的像素量和分块数，以及滑动时的帧间隔，再决定优先优化哪一环。