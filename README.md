# Holo-Cat V1 · 霓虹几何灵猫

ESP32-2432S028R，4 MB Flash，无 PSRAM。为 50 mm 方形棱镜设计，黑底居中显示 200×200 像素。横屏默认镜像 4，偏移 (60,20)。竖屏偏移 (20,60)。启动优先采用已保存的镜像。

## 从这里开始

1. 在项目根目录用 PlatformIO 执行 `pio run -e cyd`。确认端口属于本板后执行 `pio run -e cyd -t upload --upload-port COM4`，按实际端口替换 COM4。生成的 firmware.bin 是应用镜像，不包含引导程序或分区表。
2. 串口 115200，使用 LF 或 CRLF，每条指令单独一行。等到 `[M4] READY logic=0 render=1` 后输入 `help`、`pet status`。空板看到 `ACK=none` 属于正常现象。无网络设置时从 12:00 离线走时。
3. 放好棱镜，用 `disp mirror 4` 到 `disp mirror 7` 选定方向，确认猫咪正立、HUD 可读。用 `disp bl auto` 恢复自动背光。设置会立即生效，镜像会保存。

## 硬件与 CN1

|功能|引脚或参数|
|---|---|
|ILI9341 240×320|MISO 12，MOSI 13，SCLK 14，CS 15，DC 2，RST -1，写 40 MHz，读 20 MHz|
|背光|GPIO21 PWM|
|背面 RGB|红 4，绿 16，蓝 17，低电平亮，Gamma 校正|
|板载光敏 R21|GPIO34，ADC1，0 dB|
|CN1 I²C|SDA 27，SCL 22，100 kHz，超时 20 ms|
|其他保留脚|触摸 CS 33，BOOT 0，GPIO32 保留。V1 通过 MPU 检测拍桌|

**断电接线。** 按板子与模块丝印确认供电脚，使用支持 3.3 V 的模块，共接 3V3 和 GND。各模块的 SDA 并接 IO27，SCL 并接 IO22。总线上拉到 3.3 V，避免把 5 V 上拉接入 ESP32。上电时自动探测，不需要重新烧录。没有模块也可以运行。

|模块|地址|用途|
|---|---|---|
|AHT20|0x38|温湿度，每 5 秒更新，默认温度偏移 −2°C|
|SHT20 / SHT2x|0x40|未选中 AHT20 时试读。SHTprobe=40 仅表示候选，pet status 的 SHT=1 表示温湿度均通过校验。沿用 env temp_off 偏移|
|BMP280 或 BME280|0x76 或 0x77|气压，每 5 秒更新，36 个 5 分钟均值记录趋势。BME 仅用气压|
|MPU6050|0x68 或 0x69|40 Hz 加速度，倾斜、拍桌、摇晃|
|BH1750|0x23|可选光照，自动模式下优先于 R21|

### 模块到货后的三步校准

1. **发现设备**。执行 `demo stop`、`cat preview off`、`i2c scan`。等待约 3 秒，核对地址，再用 `pet status` 核对 HW 在线位和实际读数。地址应答不能证明数据有效。连续 5 次读数失败会停用对应模块，修复接线后上电，或用 `i2c rescan` 重探并重建气压历史。
2. **校正朝向和水平**。轻倾观察 roll 与 pitch。若方向不合预期，执行 `imu axis 0 0 0`，按顺序把需要交换 XY、反转 X、反转 Y 的位改成 1。改轴会清除旧零偏。放平静置后执行 `imu cal`，再查水平读数。没有真实 MPU 时归零会返回 ERR。
3. **校正拍桌与温度**。执行 `sensor live on`，分别打字和拍桌数次，比较 a_hp 峰值。选择高于日常打字峰值且低于轻拍峰值的阈值，如 `imu tap_th 0.45`。温度稳定后按「新偏移 = 旧偏移 + 参考温度 − 当前显示温度」设置 `env temp_off -2.0`。等待下一次采样复核，最后 `sensor live off`。

LIVE 每秒约 5 行。a_hp 是两次输出之间真实 MPU 的最大去重力幅值，单位 g。其余读数包含当前模拟覆盖。valid 的三位依次表示温湿度、气压、IMU 数据可用性。无硬件时可能显示占位值，校准前先检查 pet status 的 HW 和 mask。

## 串口速查

下表中斜线分隔可选参数。镜像、光敏源、轴映射、水平零偏、温漂、拍桌阈值和 WiFi 配置保存在 NVS 的 holocat 命名空间。

|类别|命令|说明|
|---|---|---|
|显示|`disp mirror 0..7`、`disp bl 5..100`、`disp bl auto`、`disp dma 0/1`|方向、手动或自动背光、同步或 DMA|
|灯光|`rgb R G B`、`rgb breath`|每通道 0..255，恢复呼吸|
|光敏|`ldr mode auto/ntp/hw`|自动、时钟曲线、强制 R21。自动模式下 R21 连续 30 秒贴近量程端点会转用时钟曲线|
|光敏诊断|`ldr scan`、`ldr blackout`、`ldr bright`、`ldr dark`、`ldr auto`、`ldr reset`|量程、诊断熄屏、明暗采样、学习范围、恢复板载配置|
|预览|`cat preview calm/sleep/hot/cold/storm/hungry/poop/tap/shake/tilt/off`|off 恢复自主运行|
|视觉|`cat theme 0..6`、`cat tilt -40..40`、`cat hud`、`cat blink`|主题、姿态、HUD、双眨眼|
|环境|`env lux 0..1`、`env temp C`、`env hum 0..100`、`env press_drop hPa`、`env reset`|气压降示例 −4.5。reset 终止剧本并恢复传感器和正常时钟|
|姿态|`imu tap`、`imu shake g`、`imu tilt roll pitch`|瞬态轻拍、晃动、保持倾斜。角度 −90..90|
|总线|`i2c scan`、`i2c rescan`、`sensor live on/off`|扫描、重新初始化、实时流|
|校准|`imu axis swap invX invY`、`imu cal`、`imu tap_th 0.05..1.79`、`env temp_off -30..30`|轴参数各取 0 或 1|
|联网|`wifi set SSID PASS`、`wifi sync`、`wifi clear`|保存并对时、立即对时、清除并保持离线|
|时间|`time set HH:MM`、`time scale 1..3600`|模拟时间及倍速，env reset 返回实际时钟|
|养成|`care feed/clean/hungry/poop`|喂食、清理、触发饥饿或排泄|
|剧本|`demo list`、`demo run poke_cat/storm_night/full_day`、`demo stop`|剧本期间先 stop 再手动调整模拟输入|
|诊断|`help`、`pet status`、`pet health`、`pet health reset`|命令、状态、健康、仅重置 FPS 极值|

### WiFi 与时间

可用 `wifi set "My Network" "My Password"` 输入带空格的字段，SSID 至多 32 字节，密码至多 64 字节。使用可信串口，输入内容可能被终端本地记录。固件不会在回执和健康报告中输出凭据。NVS 未配置加密，转交设备前请清除配置。

首次启动无 NVS 配置时读取 WIFI_SSID 与 WIFI_PASS 宏，默认均空。wifi clear 写入空凭据并保留明确离线选择，避免下次启动重新启用编译时凭据。重新执行 wifi set 即可恢复。UTC+8 对时使用 ntp.aliyun.com 和 pool.ntp.org，最多 10 秒，结束即关闭无线电，每 8 小时重试。手动请求先返回 pending，随后报告 synced、timeout 或 invalid。手动模拟时间期间，执行 env reset 才会显示后台时钟。

## 终验与长稳

开测先用 `help` 检查完整回执，执行 `pet health reset`。逐项运行，每组等到自动结束再开始下一组。

|指令|时间轴与观察点|
|---|---|
|`demo run poke_cat`|30 秒。拍桌、HUD、6 秒左倾、11 秒右倾、16 秒排泄、24 秒清理弯眼|
|`demo run storm_night`|60 秒。19:00 黄昏，10 秒渐暗，20 秒暴雨，32 秒切 23:30 加速入眠，44 秒轻拍不醒，50 秒摇醒并出现起床气|
|`demo run full_day`|90 秒。午夜开始，960 倍速，13:30 高温，18:00 讨食，自动恢复，深夜再次入眠|
|`pet health`|检查 demo=off、FPS 极值、堆、两核栈、I²C 读数错误和运行时长。首次完整帧率窗口前极值为 0。ResetReason 为 ESP32 重启原因码|
|`pet status`|确认 mask=0x0、scale=1。演示结束或中止会恢复之前的情绪与养成，不保留演示中的饥饿、排泄或起床气|

关闭其他串口程序，在装有 pyserial 的环境运行 `python tests/soak.py COM4 > soak.log`。依次重复三套剧本 10 轮，耗时约 30 分钟。脚本不刷机、不写 NVS。检查 END failures=[]、Uptime 连续增长、各次 FreeHeap 无持续下降、栈水位和错误数。FPS 为实际推帧间隔统计，约一秒的采样窗口会有轻微波动。外接模块和联网需要单独实测。

开发回归可在 Visual Studio x64 开发者命令行或带 g++ 的 POSIX 环境执行 `python tests/host.py`。离线与模拟网络分别运行，覆盖显示、光敏、状态机、寄存器样本、剧本、计时回绕和凭据存取。历史验收见 [M3.md](M3.md)。

Core 1 以 33/33/34 ms 节拍推帧。200×200 索引画布、两条 200×8 RGB565 条带与 LUT 合计 46,912 字节。Core 0 负责采集、10 Hz 逻辑和串口。新增剧本只使用固定结构与时间差，不分配每帧缓冲。

## V1 基线实测

2026-12-17，COM4 空板，未接 I²C 模块，WiFi 离线，横屏 4，DMA 开。刷写校验通过。静态 SRAM 104,280 / 327,680 B，应用 Flash 1,160,945 / 1,310,720 B。

[测试采样记录](tests/soak-v1.csv) 包含 222 个采样点。运行 1,824 秒，三套各 10 次，190 个预期状态或标记及 30 次退出清理检查通过。未发生重启。另测手动中止，确认 mask=0x0、scale=1、demo=off。

- FPS 极值 29.92–30.05，结束时 30.01。重置后尚未形成采样窗口的 0 不计入极值。
- FreeHeap 从 207,436 降至 207,244，再降至 207,200 B。最后 61 个采样点保持稳定，未见逐轮下降，两次变化原因未定位。
- MinFreeHeap 194,552 B，LargestInternal 110,580 B，Core 0 / Core 1 最低栈余量 2,888 / 4,496 B。I²C 读数错误 0，未接外设，无法据此判断模块可靠性。
- 联网与外接模块输入仅以电脑端模拟验证。串口读数可验证状态，棱镜观感需现场确认。

应用镜像 SHA-256 为 348356b8c410f9f572c88371582f840026159fd46afeb767499d3b884534628f.
