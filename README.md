# AIWatch

AIWatch 是运行在 Orange Pi 3B 上的智能手表原型。项目使用 Ubuntu ARM64、C17、LVGL 9.6.0 和 wiringOP，搭配微雪 1.69 英寸 240×280 触摸屏（ST7789V2）。LCD 通过 SPI 刷新，触摸和传感器使用两条独立的 I²C 总线。

## 从表盘开始

**P6.2 追光表盘** 显示月日、星期和 24 小时时分。下方是今日步数与累计活动分钟数。亮点在蓝色光弧上标示步数目标进度，达标后停在右端。数据取自 Stats 的同一份缓存。未读到时间、数据不可用或跨日后快照还未更新时显示 `--`，并隐藏进度点。步数超过 99,999 时表盘显示 `99999+`，Stats 保留完整数值。

**抬腕亮屏** 在表盘熄屏后抬腕，时间和统计在亮屏前更新，光点用约 300 毫秒沿光弧移动到当前进度。没有可见进度时保持静止。触摸唤醒、闹钟、专注提醒和从菜单返回都不触发动效。动画中按下可直接操作表盘，离页、熄屏即停。

**P6.3 应用菜单** 轻点表盘打开菜单。右上角单击一次立即按星轨 → 蜂窝 → 列表 → 星轨切换，图标提示下一种布局。左上角回到原表盘。存储可用时自动保存布局，重启后恢复。三种布局的页码和滚动位置分别在本次运行中保留。

- 星轨每页最多七项，左右滑动一次翻一页。只有一页时隐藏页点。
- 蜂窝按两列、三列交错排列，靠近中心的图标放大。当前七项一屏显示，有更多应用时可上下滑动。
- 列表上下滑动，点击整行进入。滚动中的轻点会先停止滚动。可随时点击顶部按钮。

**星轨菜单** 从表盘打开时，六个外围图标在约 230 毫秒内展开，中心为运动。按下时图标缩至约 89%，标题显示中文名称。原位轻触松手进入应用。长按、滑出热区或移动超过 14 像素会取消，滑回来也不会误开。点左上角返回，外圈用约 170 毫秒收拢。展开、收拢过程中按下的手指不会触发图标。

**信息页过渡试点** 从星轨左下角的“信息”进入和返回时，页面内容水平移动 16 像素，约 150 毫秒。其他应用保持直接切换。从应用返回时始终显示完整菜单。以上时长为动画设定值，实机观感受屏幕刷新速度影响。

在表盘向下滑可播放全屏表情，约每 2 秒切换一次，包含底色渐变和眨眼动画。播放时保持亮屏，轻点返回表盘并重新计算空闲时间。

| 星轨位置 | 入口 | 用途 |
| --- | --- | --- |
| 左下 | Info | 查看版本、构建时间、硬件、CPU、内存和传感器采样状态 |
| 正下 | Settings | 调节熄屏时间、USB 音量、抬腕亮屏开关和屏幕方向 |
| 中心 | Motion | 查看今日与本次步数、抬腕唤醒次数、运动状态、三轴读数和姿态角 |
| 正上 | Clock | 在同一页查看闹钟、倒计时、专注钟和秒表的状态 |
| 右下 | Voice | 录音后用 Vosk 离线转写中文问题，用 eSpeak NG 播报时间、星期或日期 |
| 右上 | Health | 查看指尖心率、估算血氧和已保存记录数，持续接触时周期性刷新 |
| 左上 | Stats | 查看今日目标、步行时长、七天趋势和健康历史 |

### Info

默认打开 **About**，保留硬件、Git 版本、构建日期和时间。点 **System** 切换到系统状态。只在系统页可见且亮屏时每秒向后台请求一次快照，切换回 About、离页或熄屏后停止请求。初次进入或唤醒后的 CPU 需要两次采样，暂时显示 `--`，无效读数也用 `--` 标识。

- **CPU (all)** 按全机统计，空闲包含 iowait。**App CPU** 是 AIWatch 所有线程消耗的 CPU 时间除以经过的时间，100% 代表一个核心。
- **RAM (all)** 以 MemAvailable 和 MemTotal 计算，**App RSS** 是进程常驻内存，单位 MiB。
- **MPU6050** 复用运动线程的状态。Sampling 表示有新鲜样本，No data 表示暂无有效样本，Stopped 表示线程未启动，I/O error 表示最近一次设备访问失败。
- **MAX30102** 只在 Health 页采样。Idle 表示空闲，Stopping 表示正在停止，Last error 表示上次测量流程出错。系统页不会主动探测传感器，空闲时无法确认物理连接。

### Stats 统计

从应用菜单点“统计”进入。左右滑动切换“今日统计”“近七天”和“健康记录”。左上角返回菜单，再次进入默认显示今日。

- **今日统计** 显示步数、每日目标、活动时长和完成百分比。轻点进度弧、步数或目标，滑动滚轮选择 500 至 30,000 步，每档 500 步，初始为 8,000 步。点“保存”应用，点“取消”或左上角返回保留原值。达标后进度弧停在右端，步数继续累加。每天最多提示一次，熄屏时留到当天本次运行的下一次亮屏，闹钟和专注提示优先。
- **活动** 显示估算步行时长。第三个有效步峰确认起步时补记前两段时间，此后累加相邻有效步峰的间隔。超过 1.2 秒未出现有效步峰或采样中断后重新确认。离开页面和熄屏时仍累计，清零“本次”不影响当日统计。
- **近七天** 以本地日期为准，右端为今天。点任意一列查看日期、步数、当日目标和活动分钟数。绿色底色标出所选日。零步显示短柱并计入日均，缺少记录的日期显示灰线和“暂无记录”，不计入日均。旧记录缺少目标或活动时间时，对应数值显示 `--`。
- **健康记录** 可从今日页底部直接进入。每页四条，向上滑或点下箭头查看较早记录，向下滑或点上箭头返回。列表与健康应用共用同一组测量数据，时间显示本地日期及时分。缺测值显示 `--`，时间待定显示 `--:--`。血氧为未标定估算值。

### Clock

点选卡片进入工具，按 **Back** 返回 Clock。运行中的计时和已启用的闹钟在离开页面或熄屏后继续工作。程序退出或设备关机后不会继续计时或响铃。

- **Alarm** 使用 24 小时制。滑动时、分滚轮，核对 `Today` 或 `Tomorrow`，点 `Enable Alarm` 启用一次性闹钟。修改时间前先点 `Disable Alarm`。到点自动亮屏并尝试通过 USB 声卡响铃，点 `STOP` 停止。
- **Timer** 用分、秒滚轮选择 1 秒至 59 分 59 秒，初始为 1 分钟。可暂停、继续，点 `Reset` 回到滚轮并保留上次时长。
- **Focus** 提供 10、25、30、60 分钟四档，默认 25 分钟。运行和暂停期间锁定档位，重置后可重新选择。自然结束时亮屏提示 `Focus complete`。
- **Stopwatch** 支持开始、暂停、继续、清零和分段计时。运行中点 `Lap` 记一段，可滑动查看最近 20 段用时。暂停后点 `Reset` 清零。

### Settings 和 Motion

- `Screen off` 可选 15、30、60 秒，默认 30 秒。熄屏后的第一次触摸只唤醒背光，松手后再点才操作界面。
- `Raise to wake` 默认开启。关闭后仍可触摸唤醒，计步和 Health 的晃动检测继续工作。
- `Screen axis` 表示**指向屏幕正面的 MPU6050 轴**，默认 `+Z`。每点一次依次切换 `+Z → -Z → +X → -X → +Y → -Y → +Z`。原来为 `+Z` 的模块翻面后可选 `-Z`。该选项仅影响抬腕判断，三轴和 Pitch、Roll 仍按芯片坐标显示。
- 运动概览按本地日期显示今日步数、目标和活动分钟数，与表盘和 Stats 共用缓存。进入时用约 280 毫秒展开进度弧，达到目标后弧线停在最右端。统计不可用时显示 `--`，零步时显示 `0`。超过 99,999 步时概览显示 `99999+`。
- “本次”统计程序启动或上次清零以来的步数，连续三个节奏相近的步峰会回补起步步数。点“运动详情”可查看本次步数原值、运动状态、三轴加速度和角速度、俯仰角及横滚角。“抬腕”只统计本次运行期间抬腕触发的亮屏，触摸、闹钟和亮屏时抬腕均不计入。
- 在详情中点“本次清零”，等约半秒后在三秒内点“确认清零”。此操作保留今日总数、活动时间和抬腕次数。超时、熄屏、离页或传感器离线会取消确认。左上角从详情回概览，再点一次回到原菜单位置。
- 熄屏时间、USB 音量、抬腕开关和屏幕方向会在下次启动时恢复。声卡缺席时显示 `No audio`，保留已有音量，接回 `hw:Device` 后自动尝试恢复。

## 目录结构

```text
AIwatch/
├── CMakeLists.txt            # 定义 aiwatch 和 aiwatch_ui
├── lv_conf.h                 # LVGL 配置
├── cmake/generate_version.cmake  # 构建时生成版本信息
├── scripts/
│   ├── p5_baseline.py       # 采集单场景负载和逐秒数据
│   ├── p5_guide.py          # 引导实机操作四个亮屏场景
│   ├── upgrade.sh            # 编译、备份、安装、重启和失败回滚
│   └── check_version.sh      # 核对版本、自启状态和运行文件
├── tests/
│   ├── system_test.c         # 系统指标与后台采样启停测试
│   ├── motion_service_test.c # 合成运动样本测试
│   └── storage_service_test.c # 隔离数据库与跨日测试
├── examples/
│   └── lcd_first_frame.c     # LCD 硬件测试示例
└── src/
    ├── main.c                # 独立的命令行时钟入口
    ├── lcd.c
    ├── lcd.h                 # LCD 初始化、SPI 刷屏和背光控制
    ├── app/                  # 应用入口、主循环、硬件适配、熄屏、闹钟和后台采样
    ├── drivers/
    │   ├── max30102/         # I²C 配置、红光与红外 FIFO 读取和关断
    │   ├── mpu6050/          # 加速度计和陀螺仪
    │   └── touch/            # I²C 触摸读写和坐标解析
    ├── services/
    │   ├── alarm/            # 一次性闹钟和触发时间
    │   ├── asr/              # Vosk 离线转写
    │   ├── audio/            # USB 录音、播放、音量和 WAV 读写
    │   ├── blood_oxygen/     # 信号质量检查、光学比值和估算 SpO2
    │   ├── heart_rate/       # 指尖接触判断、脉搏峰检测和 BPM 估算
    │   ├── motion/           # 姿态、计步、抬腕和晃动判断
    │   ├── qa/               # 本地时间、星期和日期问答
    │   ├── statistics/       # 目标校验和七天汇总
    │   ├── storage/          # SQLite 建表、设置、活动统计与 Health 历史
    │   ├── stopwatch/        # 秒表和分段计时
    │   ├── system/           # Linux CPU 和内存快照
    │   ├── time/             # Linux 本地时间读取
    │   ├── timer/            # 可设定时长的倒计时服务
    │   └── tts/              # eSpeak NG 中文语音合成
    └── ui/
        ├── components/       # 时钟滚轮、倒计时控件、表情绘制和专注完成提示
        └── screens/          # 表盘、Apps 和各应用页面
```

`src/app/app.c` 是手表界面 `aiwatch_ui` 的入口，负责初始化设备和 LVGL、连接各页面、运行主循环及释放资源。Focus 和普通 Timer 各持有独立的计时状态，共用倒计时服务与显示控件。Focus 页、全屏 Face 和完成提示共用同一个表情绘制组件。

顶层 CMake 定义可执行目标。`app`、`drivers`、`services` 和 `ui` 在各自的 `CMakeLists.txt` 中通过 `target_sources()` 把源文件注册到 `aiwatch_ui`。

## 构建

在 Orange Pi 上安装 C/C++ 编译环境、Git、CMake 3.21 或更新版本，以及提供 `wiringPi` 链接库的 wiringOP。图形版还需要 `pkg-config`、`libasound2-dev`、`libsndfile1-dev`、`libfreetype-dev` 和 `libsqlite3-dev`（SQLite ≥ 3.24）。若本机只有 `libsqlite3.so.0`，CMake 也可使用 `build/sqlite-headers/sqlite3.h` 作为对应版本的头文件。清理整个 `build` 或换机后，建议安装系统开发包。首次配置时，CMake 会获取项目固定版本的 LVGL。

语音问答构建还需要 `libjson-c-dev`。下载并解压 Vosk 0.3.45 的 Linux ARM64 库和中文小模型 `vosk-model-small-cn-0.22`。运行时用 `espeak-ng` 合成中文回复，用 `fonts-wqy-zenhei` 显示屏幕上的转写文字。 [Vosk 发布包](https://github.com/alphacep/vosk-api/releases/tag/v0.3.45) [Vosk 中文模型](https://alphacephei.com/vosk/models)

下列路径与当前香橙派一致。换设备时，将 `AIWATCH_VOSK_DIR` 指向同时包含 `vosk_api.h` 和 `libvosk.so` 的目录，将 `AIWATCH_ASR_MODEL_DIR` 指向解压后的模型目录。

```bash
cd /home/orangepi/AIwatch
cmake -S . -B build/cmake-debug -DCMAKE_BUILD_TYPE=Debug \
    -DAIWATCH_VOSK_DIR:PATH=/opt/aiwatch/vosk-0.3.45
cmake --build build/cmake-debug --target aiwatch_ui aiwatch --parallel 2
./build/cmake-debug/aiwatch_ui --version
```

`aiwatch_ui` 是图形程序，`./build/cmake-debug/aiwatch` 是独立的命令行时钟。已有构建目录时，日常开发只需构建 `aiwatch_ui`。构建时若工作区有改动或未跟踪文件，Info 和 `--version` 中的 Git 版本会带 `-dirty`。提交代码后需要重新构建才会显示新提交号。

## 运行与验证

### P6.4.3 统计页独立构建和试跑

执行 `bash scripts/p643_check.sh`，在 `build/p643/cmake` 构建调试版，检查统计、健康、运动、菜单和休眠唤醒。统计测试覆盖目标编辑、七天选日、健康翻页、跨日和存储离线。预期最后输出 `[PASS] P6.4.3 build and offline checks`。

确认没有重要计时和闹钟后，运行 `bash scripts/p643_try.sh`。试跑暂停开机服务，使用独立的临时数据库。初始今日 6,420 / 8,000 步、32 分钟，七天累计 41,180 步、日均 5,883 步。第三列是零步，第四列是 9,200 步。五条虚构健康记录分两页。按 Ctrl+C 退出，脚本恢复原服务。用 `systemctl is-active aiwatch-ui.service` 检查是否为 `active`。

### P6.4.2 健康页独立构建和试跑

执行 `bash scripts/p642_check.sh`，在 `build/p642/cmake` 构建调试版和离屏测试。检查健康状态、心率与估算血氧配对刷新、移指保留、历史记录、运动和菜单。预期最后输出 `[PASS] P6.4.2 build and offline checks`。

确认没有重要计时和闹钟后，运行 `bash scripts/p642_try.sh`。试跑暂停开机服务，使用独立样例库，健康记录初始为零，测量来自传感器。退出试跑请按 Ctrl+C，脚本会恢复原服务。用 `systemctl is-active aiwatch-ui.service` 检查是否为 `active`。

### P6.4.1 运动页独立构建和试跑

运行 `bash scripts/p641_check.sh`，在 `build/p641/cmake` 构建七个真实应用和离屏测试。检查包含运动进度、静置停刷、三轴数据显示、跨日、传感器断开、清零确认和三种菜单的返回路径。最终应看到 `[PASS] P6.4.1 build and offline checks`。

没有重要计时或闹钟时可运行 `bash scripts/p641_try.sh`。试跑会暂停开机服务，使用独立样例库，初始为 6,420 / 8,000 步、活动 32 分钟，本次步数从零开始。行走后测试清零，返回概览核对今日累计不变。按 Ctrl+C 退出后由脚本恢复原服务，检查 `systemctl is-active aiwatch-ui.service` 返回 `active`。

### P6.3 独立构建和试跑

先运行 `bash scripts/p63_check.sh`。它在 `build/p63/cmake` 构建含演示资源的预览版，不停止服务或使用正式库。检查覆盖 7、15、30 项菜单、快速切换、拖动取消、翻页与边界、返回位置、静置停刷、Stats 翻页、休眠唤醒、布局存取和原有回归项目。最后应出现 `[PASS] P6.3 build and offline checks`。

确认没有重要计时或闹钟后再运行 `bash scripts/p63_try.sh 15`。可改为 7 或 30；不带参数时为 7。前七项为原应用，额外入口为编号 Demo，部分图标重复，仅用于导航测试。试跑版复用 P6.2 的独立样例库创建工具，每次在 `/run/aiwatch-p62-*/test.db` 创建新库，示例为 6,420 / 8,000 步、32 分钟，抬腕 ON、屏幕轴 -Z、15 秒熄屏。示例随系统重启清除。试跑会暂时停止开机服务，中断计时和本次闹钟。按 Ctrl+C 退出后确认服务恢复为 `active`。

正式构建默认关闭 `AIWATCH_MENU_PREVIEW`，不含演示入口及其位图。在正式库内单独使用 `menu_settings` 表保存布局，不改变旧设置表和数据库版本。验证持久化时先切换布局，等写入完成，正常重启后再打开菜单检查。重复运行临时试跑会使用新的示例库。

图形资源已随源码提供。修改字形、图标或背景时才需在有 Node.js 和 sharp 0.35.6 的开发环境执行 `node scripts/p61_art.cjs` 重新生成 `p6_art.inc`。设备构建直接链接只读像素，无需这些工具。后续再评估切换表盘和快捷入口。

### P5.1 系统状态与性能基线

先按上文配置 CMake。下列测试使用合成计数和 Linux 本机进程读数，不操作 LCD、传感器或数据库。

```bash
cmake --build build/cmake-debug --target system_test --parallel 2
./build/cmake-debug/system_test
```

手表端检查 About 与 System 的切换，确认 CPU 约 1 秒后出现。熄屏再唤醒时 CPU 应重新起算。反复返回 Apps 后重新进入 Info 应先显示 About。检查 Health 退出后 MAX30102 恢复 Idle，并确认 Motion 与抬腕唤醒仍正常。

性能对照时使用相同版本配置和亮度、相同操作节奏，避开后台编译。以下命令默认采样已安装服务。先回到表盘，等屏幕熄灭并放平。熄屏连续测三个 30 秒窗口，然后依照向导完成表盘 10 秒、星轨菜单静置 20 秒（熄屏设为 30 或 60 秒）、Stats 20 秒和 Health 30 秒。Health 有效接触可能保存一次实际测量。

```bash
python3 scripts/p5_baseline.py sleep --rounds 3 --seconds 30
python3 scripts/p5_guide.py
```

结果位于 `build/p5/`。场景由操作者确认，程序每秒读取进程和系统计数，P95 使用最近秩。observer_cpu_pct 仅计采样循环自身的 CPU 时间。主线程主动上下文切换次数不能直接换算成唤醒次数、帧率或功耗。单次短测用于定位候选问题，评估优化效果时每个场景建议重复三轮。前台调试可对单场景指定 `--pid`，不要并行启动多个硬件实例。

### P5.2 翻页与显示验证

屏幕仍使用 RGB565，SPI 请求频率仍为 32 MHz。分区缓冲为 64 行，另用一屏内存保存已成功发送的像素，比 32 行方案多占约 147 KiB 静态内存。首次整屏写入后，后续刷新跳过相同内容，邻近的变化合并成窗口。仅在 Apps、Stats 接受按压时把触摸读取周期改为 20 ms，松手或读失败后恢复 LVGL 默认周期。Stats 横向分页使用中心吸附，松手动画为 160 ms。实际采样周期仍受同步写屏影响。

下列检查不占用硬件。回放使用真实 LVGL 和模拟时钟，验证快滑吸附、标签、首屏、重复刷新和每一块的像素一致性。回放帧数只用于检查刷新逻辑。

```bash
cmake --build build/cmake-debug --target display_swipe_test --parallel 2
./build/cmake-debug/display_swipe_test
python3 -B tests/p52_report_test.py
```

性能采样默认关闭。在独立目录开启后，正常退出时从标准输出读取数据，程序运行时不逐帧打印。测试前检查计时和闹钟，先停开机服务，用一次性数据库前台运行，按 Ctrl+C 正常退出后恢复服务。

```bash
cmake -S . -B build/profile -DCMAKE_BUILD_TYPE=Debug -DAIWATCH_PROFILE=ON \
    -DAIWATCH_VOSK_DIR:PATH=/opt/aiwatch/vosk-0.3.45
cmake --build build/profile --target aiwatch_ui --parallel 2
```

以下示例使用 `/run` 下独立的临时空库，重启后清除。History 数据量可能与日常环境不同。每轮保留独立日志。

```bash
(
    set -e
    sudo -v
    tmp=$(sudo mktemp -d /run/aiwatch-swipe-XXXXXXXX)
    trap 'sudo systemctl start aiwatch-ui.service' EXIT
    sudo systemctl stop aiwatch-ui.service
    log="build/profile/swipe-$(date +%Y%m%d-%H%M%S).log"
    echo "$log"
    sudo env AIWATCH_DB_PATH="$tmp/test.db" \
        AIWATCH_ASR_MODEL_DIR=/opt/aiwatch/models/vosk-model-small-cn-0.22 \
        ./build/profile/aiwatch_ui > "$log"
)
python3 -B scripts/p52_report.py build/profile/swipe-*.log
```

- 每次等页面停稳后再操作。Apps 轻点进入和返回，Stats 按 Today、7 days、History、7 days、Today 往返，另测快速反向滑动、轻点、目标滚轮和熄屏唤醒。比较同样节奏、数据量和构建选项下的多轮结果。
- 一次 LVGL 刷新的最后一块完成才记一帧。零传输记录只做日志校验，表盘统计排除启动首刷，未按背光状态拆分。FPS 和帧间隔 P95 只统计同次手势内相邻的位移帧，包含松手后的吸附，也包含按住不动导致的间隔。pixels 为实际提交的像素，flushes 为 LVGL 分块数，writes 含 SPI 命令、参数及数据写入。SPI 系统调用计时已包含在 LCD 耗时内。
- press 从程序接受按下算起，move 从首次位移回调算起，均截至首个位移帧完成。nav 从释放到切换页面首次刷完，只匹配释放后 500 ms 内开始渲染的非滚动切页。三者都不含物理触点到首次读取、面板扫描和人眼感知时间。单次最多保存 4096 帧，溢出、写屏失败或日志不完整时报告会报错。

### P5.3 熄屏调度与线程负载

熄屏时停止表盘定时器和 LVGL 显示刷新。主循环仍约每 50 ms 处理一次输入和定时任务，运动采样线程继续按原有的 20 ms 间隔工作。Motion 的页面更新仅在可见时进行，抬腕事件仍由主线程读取。表盘亮屏静置超过 1 秒后按 LVGL 的下一次任务时间等待，最长为默认刷新周期。其他页面和交互期间仍使用原来的 1～10 ms 等待。

触摸、抬腕、闹钟、专注完成和 Health 检测到接触均可请求唤醒。主循环先同步可见页面，再重绘并通过差分刷新发送变化，写屏成功后才打开背光。唤醒触摸一直屏蔽到读到零触点。触摸初始化失败时继续保持亮屏。

**先执行离屏检查。** 使用独立目录 `build/p53/cmake`，不停止开机服务。测试使用虚拟时钟、模拟 LCD 和独立测试数据库，不能代替实机响应和负载测量。

```bash
cd /home/orangepi/AIwatch
bash scripts/p53_check.sh
```

预期最后显示 `[PASS] P5.3 build and offline checks`。检查包括熄屏 90 秒无 LCD 写入、跨分钟唤醒首帧、触摸屏蔽、反复休眠、保持亮屏和显示失败保护，以及翻页、存储、计步和采样回归。

**实机对照。** 先将已安装版本退回表盘，放平、熄屏、等到静止后采集基线。两个版本应保持相同的构建选项、外围设备和场景。

```bash
python3 -B scripts/p53_threads.py sleep --seconds 30 --rounds 3
```

单独试跑会重置进程内的计时和本次闹钟。仅在开机服务正常运行、没有其他前台实例时使用以下命令。临时空库的设置为默认值，重启后由系统清除。按 Ctrl+C 正常退出后恢复已安装版本。

```bash
(
    set -e
    cd /home/orangepi/AIwatch
    systemctl is-active --quiet aiwatch-ui.service
    test -x build/p53/cmake/aiwatch_ui
    sudo -v
    tmp=$(sudo mktemp -d /run/aiwatch-p53-XXXXXXXX)
    trap 'sudo systemctl start aiwatch-ui.service && systemctl is-active aiwatch-ui.service' EXIT
    sudo systemctl stop aiwatch-ui.service
    if pgrep -x aiwatch_ui >/dev/null; then echo "还有其他 UI 实例，停止试跑"; exit 1; fi
    sudo env AIWATCH_DB_PATH="$tmp/test.db" \
        AIWATCH_ASR_MODEL_DIR=/opt/aiwatch/models/vosk-model-small-cn-0.22 \
        ./build/p53/cmake/aiwatch_ui
)
```

试跑期间在第二个 SSH 终端执行采样。熄屏样本要求退回表盘、背光已灭、保持静置。亮屏对照用 `watchface --seconds 10 --rounds 1` 并确保采样期间没有熄屏。场景由操作者标记，如误触、唤醒或进程退出则重新采集。

```bash
cd /home/orangepi/AIwatch
python3 -B scripts/p53_threads.py sleep --pid "$(pgrep -x aiwatch_ui)" --seconds 30 --rounds 3
```

记录保存在 `build/p53/`。CPU 按单核 100% 计算，进程使用时钟滴答，线程优先使用 schedstat 运行时间。线程名 aw-motion、aw-storage、aw-health、aw-system 对应运动、存储、健康与系统状态。线程变更按每秒快照判断，只统计相邻两次都存在的同一线程。主动上下文切换次数不能直接换算成真实唤醒次数或功耗。旧版线程可能共用进程名。

实机再检查首次触摸只亮屏、松手后可点击、抬腕可唤醒、跨分钟时间立即正确、Motion 熄屏步行累计、Health 接触唤醒、闹钟和专注完成提示及秒表续计。退出试跑后检查服务为 active、enabled。开发期间已安装版本与工作区可能不同。

#### 单独诊断抬腕唤醒

在开机服务正常运行、没有其他试跑或重要计时和闹钟时，执行 `bash scripts/p53_wrist.sh`。通过构建与离屏检查后才临时停止服务，使用独立空库和 `AIWATCH_WRIST_DEBUG=1`。按 Ctrl+C 退出，确认服务恢复为 active，终端会列出最近的阶段变化。脚本仅把 [WRIST] 行写入 `build/p53/wrist-*.log`，诊断期间不要采集性能基线。

1. 在 Settings 启用 Raise to wake，根据屏幕朝上静止时的主轴设置 Screen axis。比如 Z 约为 −1 g 时选 -Z。选 15 s 后回表盘。
2. 等 `screen=OFF`，将模块侧立静止，确认出现 `phase=ARMED`。用约半秒翻到屏幕朝上，保持一秒。单纯平移、绕屏幕法线转动或保持平放不会完成这个动作。
3. 正常顺序为 ARMED → STARTING → TURNING → IN_VIEW → SETTLING → DETECTED，主循环再输出 REQUEST_WAKE 和 screen=ON。进入视野时已静止可直接显示 SETTLING。ON 表示程序已发出背光命令，亮屏效果以肉眼为准。ALREADY_VISIBLE 表示屏幕已亮或有其他唤醒请求，EXPIRED 表示主循环超过 300 ms 才取事件。

连续两帧转速达到 38°/s 才确认转动。从第一帧起最多用 2.6 秒转到可视角度（`align` ≥ 0.65）。1.35 秒后仍未到达时，朝向相对起转时的增量需要达到 0.10。首次进入视野后，须在 1.8 秒内连续稳定 160 毫秒（`align` ≥ 0.65、角速度 ≤ 25°/s、加速度模长 0.82～1.18 g）。抖动会重新计算连续稳定时间，原时限不变。若 `align` 降至 0.50 以下或超时，需要重新放下再抬起。

`align` 为滤波后重力在屏幕正面方向的归一化投影，`z` 为芯片 Z 轴加速度，`g` 为三轴加速度模长，`dps` 为去偏后合成角速度，`dt` 为与上一有效样本的间隔（毫秒）。采样中断时丢弃未完成手势，已经确认的事件保留至原截止时间且最多交付一次。关闭开关或切换安装方向会清空待处理事件。

### 模拟采样测试

以下命令在仓库根目录运行。测试只使用合成样本，不访问硬件，开机服务可保持运行。

```bash
mkdir -p build
cc -std=c17 -Wall -Wextra -Isrc tests/motion_service_test.c \
    src/services/motion/motion_service.c -lm -o build/motion_service_test &&
./build/motion_service_test
```

预期输出 `[PASS] Motion service: steps, Health hint, wrist wake`。测试覆盖静置、单点冲击、起步节奏、采样中断、六个安装方向和晃动提示。佩戴准确率需另做实机测试。

### 本地存储测试

先完成 CMake 配置，再从项目根目录构建独立测试目标。测试只在 `/tmp` 中创建私有临时目录，使用合成数据检查本地午夜、未校时数据补记、重复刷新、写锁重试和正常退出后的恢复。测试不操作硬件，不修改系统时间，也不打开正式数据库。

```bash
cmake --build build/cmake-debug --target storage_test --parallel 2 &&
./build/cmake-debug/storage_test
```

预期看到 `[PASS] Stats: backup, goals, active time, week, history` 和 `[PASS] Storage: settings, steps, midnight, clock sync, Health, restart`。测试会故意持有一次写锁，期间可能出现一次 database is locked，随后应重试成功。

### 前台运行

在已配置开机服务的设备上，先停服务，避免两个进程同时操作 LCD 和传感器。

```bash
cd /home/orangepi/AIwatch
sudo systemctl stop aiwatch-ui.service &&
sudo env AIWATCH_ASR_MODEL_DIR=/opt/aiwatch/models/vosk-model-small-cn-0.22 \
    ./build/cmake-debug/aiwatch_ui
```

- **Clock** 将熄屏时间设为 15 秒，把闹钟设在约 2 分钟后，启动秒表后离开页面，等屏幕熄灭。到点应亮屏提醒。停止闹钟后回到秒表，确认计时连续。
- **Voice** 开始录音，说一句「现在几点了」，点 `Finish` 后检查中文转写和播报。Settings 显示 `No audio` 或闹钟提示 `Audio unavailable` 时，用 `cat /proc/asound/cards` 检查 USB 声卡。当前音量设备为 `hw:Device`，播放设备为 `plughw:CARD=Device,DEV=0`。

- **P4 统计验收** 比较 Stats 与 Motion 的今日步数。改目标、退出重进，再检查重启恢复。熄屏步行十分钟，记录 Active 增量，首轮目标误差在一分钟内。静置十分钟后检查误累加。进入 7 days 逐日核对。Health 完成五次独立有效测量后，在 History 翻页，核对同一次接触不会重复新增。
- **P3 恢复验收** 修改四项设置并行走一段距离，记录今日步数。进入运动详情，确认清零后只有本次步数归零。进入 Health，保持接触等两次刷新，“查看记录”旁的条数应只加一。移指显示“上次测量”时不增加，再次接触并得到有效值后再加一。
- 按 `Ctrl+C` 正常退出，重新运行同一前台程序。校时后核对设置、当天步数和健康记录条数，本次步数从零开始。正式安装后再重启设备复核同样的项目。

完成前台测试后按 `Ctrl+C`，再恢复已安装的开机程序。

```bash
sudo systemctl start aiwatch-ui.service
```

### 传感器接线

本机 LCD 使用 `/dev/spidev3.0`，触摸使用 `/dev/i2c-2`。在 `/boot/orangepiEnv.txt` 启用 `i2c3-m0` 后，两块传感器共用 `/dev/i2c-3`。下表使用 Orange Pi 3B **物理针脚号**，断电后接线。

| 模块 | 3.3 V | GND | SDA | SCL | 悬空 | I²C 地址 |
| --- | --- | --- | --- | --- | --- | --- |
| MAX30102（GY-MAX3C10X） | UIN/VIN → 17 | 20 | 27 | 28 | INT | `0x57` |
| MPU6050（ITG/MPU-6050） | VCC → 17 | 9 | 27 | 28 | XDA、XCL、AD0、INT | `0x68`，驱动也探测 `0x69` |

面包板分别引出 17、27、28 脚，两块模块共用同名线路，供电、SDA 和 SCL 各用独立接点。

### Motion 实机验收

固定模块后，按实际安装方向设置 `Screen axis`，将熄屏时间改为 15 秒。以下是首版验收目标。

| 操作 | 观察结果 |
| --- | --- |
| 清零并静置 5 分钟 | 记录误计步数，目标为 0 |
| 再次清零，正常走 100 步 | 目标为 90～110 步 |
| 记下运动详情中的抬腕次数，每次等屏幕熄灭再自然抬腕，共 10 次 | 目标至少成功 9 次，核对计数增量 |
| 关闭 `Raise to wake` 后重复抬腕 | 保持熄屏，触摸仍能唤醒，步数继续累计 |

### Health 心率与血氧

1. 从星轨、蜂窝或列表进入“健康”。无接触时显示“请放上手指”，放稳指尖后显示“测量中”。心形的轻微缩放仅提示正在采样，节奏与实际心率无关。
2. 心率首值到达后立即显示，估算血氧随后更新。两项均有有效读数时显示“已测得”，保持接触时继续按原节奏配对刷新。缺少估值时显示 `--`。
3. 指尖保持接触时晃动表体，检查“请保持静止”提示，停稳后提示应消失。MPU6050 只提供提示，两项读数仍按光学信号质量判定。
4. 移指后“上次测量”保留最近有效值约 4 秒，再次接触或离开页面会清除旧值。等待手指时允许自动熄屏，确认新接触后可唤醒。
5. 点“查看记录”进入历史并停止采样，每页四条，向上滑或点下箭头查看更早的记录。时间未校准时显示 `--:--`。左上角由记录页回到测量页，重新开始采样，再点一次回到原菜单位置。


MAX30102 的 FIFO 标称输出 25 组红光和红外样本每秒，本机实测约 26 组每秒。程序将相邻两组样本平均后用于心率和 `R_beat` 计算，血氧参考算法使用最近 100 组 FIFO 样本。`R_beat` 是光学比值，保留在终端日志中。

健康页明确标注“估算血氧”。百分比由 MAXREFDES117 参考算法计算，当前原型尚未标定，实测验证的是出值和刷新流程。[参考算法源码](https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library/tree/72d5308df500ae1a64cc9d63e950c68c96dc78d5/src)

## 更新开机版本

本机的 `aiwatch-ui.service` 已启用，执行 `/usr/local/bin/aiwatch_ui`。服务通过 `/etc/systemd/system/aiwatch-ui.service.d/10-asr-model.conf` 设置模型目录。更换 Vosk 安装位置后，可用 `ldd build/cmake-debug/aiwatch_ui` 核对 `libvosk.so` 的实际加载路径。

在已安装且启用服务的设备上，退出前台程序，确认要部署的版本。使用普通用户执行以下命令，脚本按需调用 `sudo`。

```bash
cd /home/orangepi/AIwatch
git status --short --branch
./scripts/upgrade.sh && ./scripts/check_version.sh
```

`upgrade.sh` 会构建程序，在 `/usr/local/bin/` 下备份并校验原文件，原子替换安装文件，重启服务并观察 8 秒。替换后若启动或校验失败，脚本会尝试从备份恢复并复核。出现 `[ROLLBACK]` 表示原版本已恢复，本次升级未完成。

`check_version.sh` 只读取状态，核对当前 Git 版本、构建和安装文件、服务实际运行路径、三份 SHA-256 及开机自启状态。只做前台测试、尚未安装时，版本可能不一致。

重启设备后再次执行 `./scripts/check_version.sh`，确认输出 `[PASS]`，再在 Info 核对 Git 版本和构建时间。本机没有 RTC 备用电池，验证闹钟和日期前用 `timedatectl` 检查系统已校时、时区为 `Asia/Shanghai`。

## 本地数据

数据库默认位于 `/var/lib/aiwatch/aiwatch.db`，与源码、构建目录和升级脚本备份的程序文件分开。当前服务和前台程序均以 root 运行，首次启动创建权限为 `0700` 的专用目录。可将 `AIWATCH_DB_PATH` 指向已有私有目录中的绝对文件路径以隔离测试。数据库包含个人数据，请单独备份并限制访问。P3 只在本机保存，不连接网站或上传数据。

| 表 | 记录规则 |
| --- | --- |
| `settings` | 单行配置，含稳定的 `device_id`。未读到声卡时音量可为空，0 表示最低音量档 |
| `daily_activity` | 本地日期为主键，累计当日有效步数。清除本次步数不修改该表 |
| `health_records` | 每次接触对应唯一 `record_id`，首次有效读数建档。后续刷新分别更新最新有效 BPM 和估算血氧，缺项为空，移指显示不写库 |
| `pending_steps` | 暂存未校时的计步增量，按 Linux 启动标识和开机秒数区分 |

时间字段 `measured_at`、`updated_at` 使用 Unix 秒。无 RTC 备用电池时，校时前运动概览显示“等待校时”，Health 记录的测量时间暂为空。校时后按本次开机内的采样时间回填并分日。若整次开机都未校时，原始记录保留待核对，后一次开机不会猜测其日期。仅在人工确认系统时间正确时，可在启动前指定 `AIWATCH_TRUST_CLOCK=1`。

`src/app/data_manager.c` 用单独线程批量提交。步数一般每 15 秒保存一次，设置变化、首次有效接触、有效血氧刷新、跨日和正常退出会提前提交。突然断电可能丢失尚未提交的增量。数据库打开失败时保留原文件，界面仍可使用，健康记录页显示“存储离线”。运行中写入失败会重试，退出时最多额外重试两次。长时间不可写且队列已满时会记录错误，后续数据可能丢失。

### P4 兼容与备份

P4 首次打开已有 P3 数据库时先使用 SQLite 备份接口，在同一目录生成私有的 `aiwatch.db.pre-stats-XXXXXX` 文件，后六位随机。备份通过 quick_check 后，才在事务中创建统计扩展表。新建空库无需备份。备份失败时不扩展原库，统计页显示存储不可用提示。

| 扩展表 | 记录规则 |
| --- | --- |
| `stats_settings` | 当前默认目标和扩展结构版本 |
| `stats_day` | 按本地日期保存当日目标、有效步行毫秒和达标提示标记 |
| `stats_pending` | 未校时时按启动标识和开机秒数暂存有效步行毫秒 |

保留原四张表和 `user_version=1`，方便切回已安装的 P3 程序。P3 运行期间只记录旧版支持的数据。旧步数无法还原历史步行时长，Active 从 P4 开始采集。修改目标影响当天和后续日期，已经保存的往日目标保持不变。校时后仅将同一启动周期的暂存数据按本地日期补记。

## 如何新增功能

1. **确定模块边界**，直接读写硬件的代码放入 `src/drivers/`，功能状态和处理逻辑放入 `src/services/`，页面放入 `src/ui/screens/`。
2. **定义接口**，在头文件中声明调用方需要的函数和类型，由模块负责维护内部状态。
3. **接入应用层**，由 `src/app/app.c` 协调初始化、调用和退出。新增源文件时，在所属层的 `CMakeLists.txt` 登记。
4. **整体验收**，在服务、应用逻辑和界面全部接入后统一构建，检查新功能及相关页面、导航和设备行为。

Health 已按上述分层接入 MAX30102。`src/app/heart_rate_round.c` 管理后台采样和测量周期，LVGL 主线程读取测量结果并更新页面。通用 AI 问答安排在其他设备模块稳定之后。
