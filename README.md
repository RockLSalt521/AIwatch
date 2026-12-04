# AIWatch

AIWatch 是在 Orange Pi 3B 上运行的智能手表原型，使用 Ubuntu ARM64、C、LVGL 9.6.0 和 wiringOP。当前使用 1.69 英寸 240×280 LCD，显示通过 SPI，触摸通过 I²C。

## 已实现功能

- **三针表盘**：显示时针、分针和秒针，底部显示数字时分和日期。轻点表盘进入 Apps，向下滑进入全屏表情。
- **全屏表情**：约每 2 秒切换一次表情，切换时脸部底色渐变，待机表情会眨眼。播放期间保持亮屏。轻点返回表盘，退出后重新计算空闲时间。
- **Apps 菜单**：第一页是 Info 和 Settings，第二页是 Timer 和 Focus。左右滑动按页吸附，从图标上起滑只翻页，轻点打开应用。应用内的 Back 返回原菜单页。
- **Focus 专注钟**：提供 10、25、30、60 分钟四档，默认 25 分钟。支持开始、暂停、继续和重置，离开页面后继续计时。运行和暂停期间锁定档位，重置后恢复当前档位的完整时长。自然归零时自动亮屏，并提示一次 `Focus complete`。
- **Timer**：独立的一分钟倒计时，支持开始、暂停、继续和重置。
- **Settings**：提供 15、30、60 秒三档熄屏时间，默认 30 秒，点选后立即生效。
- **熄屏唤醒**：熄屏后的第一次触摸只唤醒背光，松手后下一次触摸才操作界面。

## 目录结构

```text
AIwatch/
├── CMakeLists.txt            # 定义 aiwatch 和 aiwatch_ui
├── lv_conf.h                 # LVGL 配置
├── examples/
│   └── lcd_first_frame.c     # LCD 硬件测试示例
└── src/
    ├── main.c                # 独立的命令行时钟入口
    ├── lcd.c
    ├── lcd.h                 # LCD 初始化、SPI 刷屏和背光控制
    ├── app/                  # 手表应用入口、主循环、硬件适配和熄屏管理
    ├── drivers/
    │   └── touch/            # I²C 触摸读写和坐标解析
    ├── services/
    │   ├── time/             # Linux 本地时间读取
    │   └── timer/            # 可设定时长的倒计时服务
    └── ui/
        ├── components/       # 共用倒计时控件、表情绘制和专注完成提示
        └── screens/          # 表盘、Apps、Info、Settings、Timer、Focus 和 Face
```

`src/app/app.c` 是手表界面 `aiwatch_ui` 的入口，负责初始化设备和 LVGL、连接各页面、运行主循环及释放资源。Focus 和普通 Timer 各持有独立的计时状态，共用倒计时服务与显示控件。Focus 页、全屏 Face 和完成提示共用同一个表情绘制组件。

顶层 CMake 定义可执行目标。`app`、`drivers`、`services` 和 `ui` 在各自的 `CMakeLists.txt` 中通过 `target_sources()` 把源文件注册到 `aiwatch_ui`。

## 构建

在 Orange Pi 上安装 C 编译环境、CMake 3.21 或更新版本以及提供 `wiringPi` 链接库的 wiringOP。首次配置时，CMake 会获取项目固定版本的 LVGL。

在仓库根目录运行：

```bash
cmake -S . -B build/cmake-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/cmake-debug --target aiwatch_ui aiwatch --parallel 2
```

- `aiwatch_ui` 是手表图形界面程序。
- `aiwatch` 是独立的命令行时钟。

## 运行与实机测试

运行命令行时钟：

```bash
./build/cmake-debug/aiwatch
```

如果设备已启用 `aiwatch-ui.service`，先暂停服务，再运行本次构建的界面程序：

```bash
sudo systemctl stop aiwatch-ui.service &&
sudo ./build/cmake-debug/aiwatch_ui
```

按 `Ctrl+C` 退出前台测试，再恢复服务：

```bash
sudo systemctl start aiwatch-ui.service
```

现有开机服务运行 `/usr/local/bin/aiwatch_ui`。设备没有 RTC 备用电池，服务启动前用 `chronyc waitsync 30 1 0 1` 等待系统校时，并使用 `Asia/Shanghai` 时区。

### 更新开机运行版本

前台测试运行 `build/cmake-debug/aiwatch_ui`，开机服务运行 `/usr/local/bin/aiwatch_ui`。新构建通过前台实机验收后，在仓库根目录安装并启动这一版：

```bash
sudo cp -p /usr/local/bin/aiwatch_ui "/usr/local/bin/aiwatch_ui.bak.$(date +%Y%m%d-%H%M%S)" &&
sudo systemctl stop aiwatch-ui.service &&
sudo install -m 0755 build/cmake-debug/aiwatch_ui /usr/local/bin/aiwatch_ui &&
sudo systemctl start aiwatch-ui.service &&
systemctl is-active aiwatch-ui.service
```

最后一行预期输出 `active`。可通过三针表盘和下滑进入 Face 确认服务已运行新版。

## 如何新增功能

1. **确定模块边界**。直接读写硬件的代码放入 `src/drivers/`，功能状态和处理逻辑放入 `src/services/`，页面放入 `src/ui/screens/`。
2. **定义接口**。在头文件中声明调用方需要的函数和类型，由模块负责维护内部状态。
3. **接入应用层**。由 `src/app/app.c` 协调初始化、调用和退出。新增源文件时，在所属层的 `CMakeLists.txt` 登记。
4. **逐步验收**。先验证新模块，再检查它涉及的现有页面、导航和设备行为。

后续可按同样方式接入 MAX30102 心率传感器、语音和 AI 助手。持续采集和网络请求可按实际需要放到后台执行，结果经线程安全的数据交接送回 LVGL 线程更新页面。