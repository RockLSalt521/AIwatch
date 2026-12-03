# AIWatch

AIWatch 是在 Orange Pi 3B 上运行的智能手表原型，使用 Ubuntu ARM64、C、LVGL 9.6.0 和 wiringOP。当前使用 1.69 英寸 240×280 LCD，显示通过 SPI，触摸通过 I²C。

## 已实现功能

- **表盘**：显示日期和时间，每秒从 Linux 系统时间更新。
- **Apps 菜单**：左右滑动切换两页，显示当前页码。从图标上起滑时翻页，轻点时打开应用。从应用返回时保留原菜单页。
- **Info**：显示设备和触摸接口信息。
- **Settings**：提供 15、30、60 秒三档熄屏时间，默认 30 秒。点选后立即生效，并重新计算空闲时间。
- **Timer**：固定一分钟，支持开始、暂停、继续和重置。使用单调时钟计时，离开页面后继续倒计时。
- **熄屏唤醒**：熄屏后的第一次触摸只唤醒背光，松手后下一次触摸才操作界面。

## 目录结构

```text
AIwatch/
├── CMakeLists.txt            # 定义 aiwatch 和 aiwatch_ui，接入各层源码
├── lv_conf.h                 # LVGL 配置
├── examples/
│   └── lcd_first_frame.c     # LCD 硬件测试示例
└── src/
    ├── main.c                # 独立的命令行时钟入口
    ├── lcd.c                 # LCD 初始化、SPI 刷屏和背光控制
    ├── lcd.h
    ├── app/                  # 手表应用入口、生命周期和 LVGL 适配
    ├── drivers/
    │   └── touch/            # I²C 触摸设备读写与坐标解析
    ├── services/
    │   ├── time/             # Linux 本地时间读取
    │   └── timer/            # 倒计时状态和计时规则
    └── ui/
        └── screens/          # 表盘、Apps、Info、Settings 和 Timer 页面
```

`src/app/app.c` 是 `aiwatch_ui` 的入口。应用层负责初始化设备和 LVGL，创建页面，运行主循环，并在退出时依次释放 LVGL、触摸设备和 LCD。

驱动层负责硬件通信，服务层维护功能状态，UI 层负责控件、显示和交互。例如，Timer 服务保存剩余时间和运行状态，Timer 页面负责按钮和读数，应用主循环负责持续更新计时。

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

## 如何新增功能

1. **确定模块边界**。直接读写硬件的代码放入 `src/drivers/`，功能状态和处理逻辑放入 `src/services/`，页面放入 `src/ui/screens/`。
2. **定义接口**。在头文件中声明调用方需要的函数和类型，由模块负责维护内部状态。
3. **接入应用层**。由 `src/app/app.c` 协调初始化、调用和退出。新增源文件时，在所属层的 `CMakeLists.txt` 登记。
4. **逐步验收**。先验证新模块，再检查它涉及的现有页面、导航和设备行为。

后续可按同样方式接入 MAX30102 心率传感器、语音和 AI 助手。持续采集和网络请求可按实际需要放到后台执行，结果经线程安全的数据交接送回 LVGL 线程更新页面。