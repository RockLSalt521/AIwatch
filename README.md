# AIWatch 智能手表项目

AIWatch 是一个基于 Orange Pi 3B 和 LVGL 的智能手表原型。当前版本支持北京时间表盘、触摸页面切换、开机自动校时、自动熄屏和触摸唤醒。

## 当前进度（2026-12-02）

- **时间显示**。通过 SPI3 驱动微雪 1.69 英寸 LCD，显示日期和时分秒。表盘每秒重新读取 Linux 系统时间。
- **开机校时**。接电启动后由 Chrony 校时，校时成功后自动点亮表盘。实测在当前网络环境下通常约 30 秒完成。
- **触摸导航**。通过 I²C2 读取触摸坐标并交给 LVGL。表盘点 **Info** 进入信息页，点 **Back** 返回表盘。
- **背光管理**。约 30 秒无操作后关闭背光。熄屏后的第一次触摸只唤醒屏幕，松手后再次点击才操作页面。
- **实机验证**。已在香橙派 3B 上验证断电重开、自动校时、页面切换、自动熄屏和触摸唤醒。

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

1. 保持网络可用，关机并拔电后重新上电。直接观察屏幕，确认校时后自动亮屏，时间正确并持续走秒。
2. 点 **Info** 进入信息页，再点 **Back** 返回。确认返回时显示当下时间。
3. 在表盘停留约 30 秒，确认背光自动关闭。
4. 点熄屏前 **Info** 所在的位置。第一次触摸应只亮屏。松手后再点一次，应进入信息页。

## 项目结构

| 路径 | 内容 |
|---|---|
| `src/main.c` | 独立的命令行时钟 |
| `src/watchface.c` | LVGL 表盘、系统时间刷新、触摸输入、页面导航和背光控制 |
| `src/lcd.c`、`src/lcd.h` | LCD 初始化、SPI 刷屏和背光控制 |
| `examples/lcd_first_frame.c` | LCD 绿色首帧示例 |
| `lv_conf.h` | LVGL 像素格式和字体配置 |
| `CMakeLists.txt` | 构建目标与 LVGL 依赖 |

## 下一阶段计划

1. 表盘增加 **Apps** 入口，通过图标菜单打开现有 **Info** 页面。
2. 加入 **Settings** 应用，支持选择 15、30、60 秒的熄屏时长。
3. 增加左右滑动翻页和页码指示，区分滑动换页与点击打开。
4. 加入 **Timer** 倒计时应用，并在实机上复测开机校时、应用导航和触摸唤醒。