# AIWatch

AIWatch 是在 Orange Pi 3B 上运行的智能手表原型，使用 Ubuntu ARM64、C、LVGL 9.6.0 和 wiringOP。当前使用 1.69 英寸 240×280 LCD，显示通过 SPI，触摸通过 I²C。

## 已实现功能

- **三针表盘**：显示时针、分针和秒针，底部显示数字时分和日期。轻点表盘进入 Apps，向下滑进入全屏表情。
- **全屏表情**：约每 2 秒切换一次表情，切换时脸部底色渐变，待机表情会眨眼。播放期间保持亮屏。轻点返回表盘，退出后重新计算空闲时间。
- **Apps 菜单**。提供 Info、Settings、Timer、Focus、Voice 和 Health。左右滑动按页吸附，从图标上起滑只翻页，轻点打开应用。应用内的 Back 返回原菜单页。
- **Focus 专注钟**。提供 10、25、30、60 分钟四档，默认 25 分钟。支持开始、暂停、继续和重置，离开页面后继续计时。运行和暂停期间锁定档位，重置后恢复当前档位的完整时长。自然归零时自动亮屏，并提示一次 `Focus complete`。
- **Timer**。独立的一分钟倒计时，支持开始、暂停、继续和重置。
- **Settings**。提供 15、30、60 秒三档熄屏时间，默认 30 秒，点选后立即生效。也可以调节 USB 扬声器音量。
- **熄屏唤醒**。熄屏后的第一次触摸只唤醒背光，松手后下一次触摸才操作界面。
- **Voice 本地语音问答**。用 USB 音频模块录音，支持手动结束和取消。结束录音后用 Vosk 离线转写，屏幕显示中文问题，并用 eSpeak NG 播报答案。支持查询当前时间、星期和日期。
- **Health 心率与血氧**。从 Apps 第二页进入，使用 MAX30102 测量指尖脉搏，同屏显示心率 `BPM` 和估算血氧 `Est. SpO2`。保持接触时持续更新，按 Back 结束测量。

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
    ├── app/                  # 应用入口、主循环、硬件适配、熄屏管理和语音后台任务
    ├── drivers/
    │   ├── max30102/         # I²C 配置、红光与红外 FIFO 读取和关断
    │   └── touch/            # I²C 触摸读写和坐标解析
    ├── services/
    │   ├── asr/              # Vosk 离线转写
    │   ├── audio/            # USB 录音、播放、音量和 WAV 读写
    │   ├── blood_oxygen/     # 信号质量检查、光学比值和估算 SpO2
    │   ├── heart_rate/       # 指尖接触判断、脉搏峰检测和 BPM 估算
    │   ├── qa/               # 本地时间、星期和日期问答
    │   ├── time/             # Linux 本地时间读取
    │   ├── timer/            # 可设定时长的倒计时服务
    │   └── tts/              # eSpeak NG 中文语音合成
    └── ui/
        ├── components/       # 共用倒计时控件、表情绘制和专注完成提示
        └── screens/          # 表盘、Apps 和各应用页面
```

`src/app/app.c` 是手表界面 `aiwatch_ui` 的入口，负责初始化设备和 LVGL、连接各页面、运行主循环及释放资源。Focus 和普通 Timer 各持有独立的计时状态，共用倒计时服务与显示控件。Focus 页、全屏 Face 和完成提示共用同一个表情绘制组件。

顶层 CMake 定义可执行目标。`app`、`drivers`、`services` 和 `ui` 在各自的 `CMakeLists.txt` 中通过 `target_sources()` 把源文件注册到 `aiwatch_ui`。

## 构建

在 Orange Pi 上安装 C 编译环境、CMake 3.21 或更新版本，以及提供 `wiringPi` 链接库的 wiringOP。图形版还需要 `pkg-config`、`libasound2-dev`、`libsndfile1-dev` 和 `libfreetype-dev`。首次配置时，CMake 会获取项目固定版本的 LVGL。

语音问答构建还需要 `libjson-c-dev`。下载并解压 Vosk 0.3.45 的 Linux ARM64 库和中文小模型 `vosk-model-small-cn-0.22`。运行时用 `espeak-ng` 合成中文回复，用 `fonts-wqy-zenhei` 显示屏幕上的转写文字。 [Vosk 发布包](https://github.com/alphacep/vosk-api/releases/tag/v0.3.45) [Vosk 中文模型](https://alphacephei.com/vosk/models)

在仓库根目录配置和构建。`AIWATCH_VOSK_DIR` 指向同时含有 `vosk_api.h` 和 `libvosk.so` 的目录：

```bash
cmake -S . -B build/cmake-debug -DCMAKE_BUILD_TYPE=Debug \
    -DAIWATCH_VOSK_DIR:PATH="$PWD/build/asr-check/vosk-linux-aarch64-0.3.45"
cmake --build build/cmake-debug --target aiwatch_ui aiwatch --parallel 2
```

- `aiwatch_ui` 是手表图形界面程序。
- `aiwatch` 是独立的命令行时钟。

## 运行与实机测试

运行命令行时钟：

```bash
./build/cmake-debug/aiwatch
```

在仓库根目录运行前台版，`AIWATCH_ASR_MODEL_DIR` 指向中文模型的解压目录：

```bash
sudo systemctl stop aiwatch-ui.service &&
sudo env AIWATCH_ASR_MODEL_DIR="$PWD/build/asr-check/vosk-model-small-cn-0.22" \
    ./build/cmake-debug/aiwatch_ui
```

在 Voice 页开始录音，说一句「现在几点了」再点 Finish。屏幕显示转写结果，扬声器播报板上的当前时间。按 `Ctrl+C` 退出前台测试，再恢复服务：

```bash
sudo systemctl start aiwatch-ui.service
```

### Health 心率与血氧

本机使用丝印为 `GY-MAX3C10X` 的 MAX30102 模块。断电后按 Orange Pi 3B 的物理针脚号接线。

| MAX30102 模块端子 | 香橙派物理针脚 | 用途 |
| --- | ---: | --- |
| `UIN/VIN` | 17 | 3.3 V 供电 |
| `GND` | 20 | 地 |
| `SDA` | 27 | I²C3 SDA |
| `SCL` | 28 | I²C3 SCL |
| `INT` | — | 悬空 |

在 `/boot/orangepiEnv.txt` 启用 `i2c3-m0`。Health 使用 `/dev/i2c-3`，模块地址为 `0x57`。触摸屏使用 `/dev/i2c-2`。

按上面的命令前台运行 `aiwatch_ui`，再按以下步骤验收。

1. 进入 Apps 第二页的 **Health**，将指尖放稳在传感器上。
2. 信号稳定时，心率实测约 6 秒首次出值，估算血氧约 8 秒首次出值。继续保持接触，检查两项读数约每 6 秒刷新一次，并和终端日志对照。
3. 移开手指，检查最近一次有效读数是否带 `Last:` 保留约 4 秒。随后血氧栏应恢复为 `--`，页面提示 `Place finger`。
4. 测量中按 **Back** 返回 Apps，检查采样是否停止。重新进入 Health 后，放上手指应开始新一轮测量。

MAX30102 的 FIFO 标称输出 25 组红光和红外样本每秒，本机实测约 26 组每秒。程序将相邻两组样本平均后用于心率和 `R_beat` 计算，血氧参考算法使用最近 100 组 FIFO 样本。`R_beat` 是光学比值，保留在终端日志中。

页面用 `Est. SpO2` 标注估算血氧。百分比由 MAXREFDES117 参考算法计算，当前原型尚未标定，实测验证的是出值和刷新流程。[参考算法源码](https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library/tree/72d5308df500ae1a64cc9d63e950c68c96dc78d5/src)

### 更新开机运行版本

开机服务 `aiwatch-ui.service` 执行 `/usr/local/bin/aiwatch_ui`。本机开机版使用 `/opt/aiwatch/vosk-0.3.45` 作为 `AIWATCH_VOSK_DIR`，并通过 `/etc/systemd/system/aiwatch-ui.service.d/10-asr-model.conf` 将 `AIWATCH_ASR_MODEL_DIR` 设置为 `/opt/aiwatch/models/vosk-model-small-cn-0.22`。安装前用 `ldd` 核对 `libvosk.so` 的实际加载路径。设备没有 RTC 备用电池，重启验收时用 `timedatectl` 确认系统已校时、时区为 `Asia/Shanghai`。

新版通过前台实机验收后，备份、安装并启动服务：

```bash
sudo cp -p /usr/local/bin/aiwatch_ui "/usr/local/bin/aiwatch_ui.bak.$(date +%Y%m%d-%H%M%S)" &&
sudo systemctl stop aiwatch-ui.service &&
sudo install -m 0755 build/cmake-debug/aiwatch_ui /usr/local/bin/aiwatch_ui &&
sudo systemctl start aiwatch-ui.service &&
systemctl is-active aiwatch-ui.service
```

预期输出 `active`。重启后，在 Voice 页确认中文转写和语音播报，再进入 Health 验证心率、估算血氧和退出后的采样停止。


## 如何新增功能

1. **确定模块边界**。直接读写硬件的代码放入 `src/drivers/`，功能状态和处理逻辑放入 `src/services/`，页面放入 `src/ui/screens/`。
2. **定义接口**。在头文件中声明调用方需要的函数和类型，由模块负责维护内部状态。
3. **接入应用层**。由 `src/app/app.c` 协调初始化、调用和退出。新增源文件时，在所属层的 `CMakeLists.txt` 登记。
4. **逐步验收**。先验证新模块，再检查它涉及的现有页面、导航和设备行为。

Health 已按上述分层接入 MAX30102。`src/app/heart_rate_round.c` 管理后台采样和测量周期，LVGL 主线程读取测量结果并更新页面。通用 AI 问答安排在其他设备模块稳定之后。