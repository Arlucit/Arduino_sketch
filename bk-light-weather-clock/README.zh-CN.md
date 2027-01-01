[Italiano](README.md) · [English](README.en.md) · **简体中文**

> 本文为中文翻译，仅供参考，如有出入以意大利语和英语版本为准。网页界面截图为意大利语。

# B.K. Light Clock — 适用于 Action 面板

适用于 **B.K. Light“LED pixel board”32×32** 面板（Action 店销售，通常通过手机 App 蓝牙控制）的俄罗斯方块风格时钟，带动态天气，由 **ESP32-S3** 驱动。ESP32 通过**蓝牙 (BLE)** 连接面板，连接你的 Wi-Fi，并在面板上显示时间、天气和消息。这是 [Tetris Weather Clock](../tetris-weather-clock/)（HUB75）项目针对该面板的版本。

> **重要：** 固件适用于 **ESP32-S3**（已在 Waveshare ESP32-S3-AUDIO-Board 上测试）。使用普通 ESP32 WROOM 时，Wi-Fi 和蓝牙同时工作几分钟后会死机。

## 从浏览器安装（无需 Arduino IDE）

**[➡ 安装页面](https://bancolab70.github.io/ESP32_sketch/bk-light-weather-clock/web/)** — 在电脑上使用 Chrome 或 Edge，并通过 USB 连接 ESP32-S3。如果是把页面当作文件打开，请使用 `web/avvia-installer.command`（Mac）或 `web/avvia-installer.bat`（Windows）。

请先关闭手机上的 B.K. Light App：面板一次只接受一个蓝牙连接。

## 首次启动

1. 连接 Wi-Fi 网络 `OrologioBK`（密码 `orologiobk`）：会打开设置页面（否则访问 `192.168.4.1`）。选择你的网络和语言。
2. 会自动找到 `LED_BLE_…` 面板；面板上会滚动显示 IP 地址。
3. 在手机或电脑上打开 `http://bkclock.local`（或该 IP）。

## 功能

- **俄罗斯方块时间**：由真实方块落下、堆叠组成的大号数字，颜色随机。
- **动态天气**（Open-Meteo），支持多个城市：第一个城市显示大号时间和天气，其他城市显示当地时间、动态图标、温度和湿度（晴、月亮和星星、云、雾、雨、雪、雷暴）。
- 除俄罗斯方块外还有 **7 种时钟样式**：数字式（大号、七段、带秒、全屏时分）和指针式（经典、简约、带日期），**4 种数字字体**和**自定义颜色**。
- 主城市**未来 4 天预报**，四角布局，显示星期、动态图标、最高和最低温度。从天气页的次日开始，可以关闭。
- **面板时钟**：面板用自带时钟显示时间，即使关闭 ESP32 也继续显示；可始终使用，或只在某个时间段使用（例如夜间）。
- **浏览器更新**：开发板会自己检查新版本，一键安装，无需数据线；也可以手动上传 `.bin` 文件，包括旧版本。
- **滚动消息**：可设置文字、颜色和大小；**表情和图片**（包括 GIF 动图），可设置每帧时间、滚动或固定以及显示秒数。消息可以**编辑**，并且在网页中始终有**预览**。
- **背景**颜色及**独立亮度**，面板亮度支持夜间时间段。
- **实时画面** `http://bkclock.local/live`：在显示器、Android 或网页上查看动态面板（点击进入全屏）。
- **多块面板级联**（最多 4 块：1、2、3、4 块排成一行，或 2×2），在网页中选择和分配，可以**克隆**（每块面板显示相同画面，默认）或**合并**为一个大屏幕，时间、天气、预报和用电页面专为两块并排面板绘制（1.7.26 新增）。各面板同步更新。*已用两块真实面板测试；三块或四块尚未测试。*
- **Home Assistant、用电量和 Alexa**（1.7 新增）：在面板上实时显示用电量和电表限额，通过 Home Assistant 控制灯光和样式，**Alexa** 把开发板识别为 Philips Hue 灯（见 [Home Assistant、用电量和 Alexa](#home-assistant用电量和-alexa)）。
- 开发板上的 **RGB LED** 显示状态颜色，亮度可通过网页、Home Assistant 和 Alexa 调节。
- 可在网页更换 Wi-Fi、重启时保留 Wi-Fi、应急热点、5 种语言（Italiano、English、español、français、Deutsch）、BOOT 键重置 Wi-Fi。

## 效果展示

固件绘图的忠实还原（相同的字体、位置和颜色）；在真实面板上，颜色取决于型号。

| 天气（主城市） | 其他城市：时间和天气 |
|---|---|
| ![天气](docs/pannello-meteo.png) | ![城市](docs/pannello-citta.png) |

| 雷暴（闪电） | 滚动消息 |
|---|---|
| ![雷暴](docs/pannello-temporale.png) | ![消息](docs/pannello-messaggio.png) |

4 天预报（周三、周四、周五、周六；雨、少云、晴、雪），图标会动：

| 预报页面 | 动画 |
|---|---|
| ![预报](docs/pannello-previsioni.png) | ![预报动画](docs/previsioni-animate.gif) |

动态图标（上为白天，下为夜晚）：

![动态图标](docs/icone-meteo-animate.gif)

网页设置页面：

![网页界面](docs/interfaccia-web.png)

## Home Assistant、用电量和 Alexa

打开 `http://bkclock.local/ha`（或从设置页面进入）：所有设置都在那里完成，无需改动固件。

![Home Assistant 页面](docs/pagina-home-assistant.png)

1. **电表限额**：白天限额（默认 3.3 kW）以及 23:30-07:00、周日和意大利法定假日的限额（默认 6 kW）。当用电量超过限额的 85% 时，用电页面会插到其他页面之前显示。超过限额的 100% 时触发**报警**：页面固定 1 分钟，黑色背景上红色边框和白色数字闪烁，然后继续轮播其他页面；如果用电量仍超限，1 分钟后再次触发。在同一页面可设置用电页面的显示秒数（默认 8 秒，超过 85% 时 20 秒）。
2. **Home Assistant**：填写你的传感器（功率 W 和当日 kWh）；页面会生成 YAML，复制到 `configuration.yaml` 或 package 中即可。使用 `bkclock.local`，因此不需要固定 IP。该文件会创建灯“Pannello BK Clock”、灯“LED scheda BK Clock”、样式选择器（0-7）、消息输入框和重启按钮，以及每 10 秒向面板发送用电量和滚动消息的自动化。
3. **面板上的用电量**：专门的页面用半圆仪表实时显示 kW 及限额（绿、橙、红），下方有一条在两条虚线之间移动的正弦波（用电越多振幅越大）；数字下方的文字每 4 秒在“kW”和今日 kWh 之间切换；只有数据是最新的（不到 30 秒）才会显示。
4. **Alexa**：开发板显示为三盏 Philips Hue 灯（“Pannello orologio”用于开关面板和调节亮度，“Stile orologio”用亮度选择样式，“LED scheda”控制 LED）。在页面中设置名称，然后说 *“Alexa, discover devices”*（Alexa，搜索设备）。适用于内置 Hue 网桥的 Echo 设备；其他设备需要 Home Assistant Cloud 之类的桥接。
5. **自行开发用的 API**：`POST /api/ha/power?w=&kwh=`、`POST /api/ha/cmd?on=0|1&br=&style=&msg=`、`POST /api/ha/led?br=0..100`、`GET /api/ha/state`、`GET|POST /api/ha/limits`、`GET|POST /api/ha/alexa`、`POST /api/reboot`。

Home Assistant 中该部分的显示效果（面板灯、开发板 LED、用电量、样式和消息）：

![Home Assistant 仪表盘](docs/dashboard-home-assistant.png)

1.7 新功能介绍视频（36 秒）：[docs/bk-light-clock-1.7.mp4](docs/bk-light-clock-1.7.mp4)。

### 开发板 LED

RGB LED（DevKitC-1 v1.0 为 GPIO48，v1.1 为 GPIO38：固件同时驱动两者）显示状态：**红色**无 Wi-Fi，**橙色**已连接 Wi-Fi 但未连接面板，**绿色**已连接面板，**蓝色**有网络流量。亮度（默认 20%）可在 `/ha`、Home Assistant 的灯“LED scheda BK Clock”或 Alexa 中设置；0% 时熄灭。设置会被保存。

## 使用方法

所有设置都在网页 `http://bkclock.local`（或面板上滚动显示的 IP）中完成。

### 时钟样式

在*设置*中，**时钟样式**菜单可更改时间页面（默认为俄罗斯方块）。菜单下方有**缩略图**：点击即可选择；卡片底部的**模拟**会按手机或电脑的时间显示时钟在面板上的效果，并在你更改样式、字体、颜色或 12/24 小时制时立即更新（俄罗斯方块在面板上是动画，模拟中是静态图）：

![时钟样式](docs/stili-orologio.png)

- **数字字体**：标准方块、细体、粗体或斜体。适用于数字样式（大号、带秒、全屏）；七段和指针式有自己的设计。
- **自定义颜色**：勾选后可选三种颜色。颜色 1 用于数字和时针，颜色 2 用于分钟和日期，颜色 3 用于秒和进度条。全屏样式中，小时用颜色 1，分钟用颜色 2。不勾选时每种样式保持默认颜色。颜色不适用于俄罗斯方块。
- 12 或 24 小时制以及日期语言同样适用于新样式。时间在面板上停留多久由**时间秒数**设置。

![时钟样式卡片](docs/scheda-stile-orologio.png)

更多字体和颜色（左：大号数字时钟，右：全屏时钟）：

![字体和颜色](docs/caratteri-e-colori.png)

### 4 天预报

该页面会在主城市天气之后自动出现，显示**今天之后**的 4 天（周六和周日为橙色）。在*设置*中，**4 天预报秒数**字段决定停留时间：设为 **0** 则不显示，也可以把 **Previsioni**（预报）设为 **Disattivate**（关闭）。温度遵循所选单位（°C 或 °F），星期遵循所选语言。面板克隆时，每块面板都会显示此页面；两块面板合并成一行时，4 天以列的形式并排显示。

### 面板时钟

在**面板时钟**卡片中选择模式并点击**应用**：

- **正常**：俄罗斯方块和天气，与之前相同。
- **始终使用面板时钟**：ESP32 发送精确时间，面板显示自己的时钟，即使 ESP32 断电也继续显示。
- **仅在某个时间段**：例如 22 点到 7 点；时间段之外恢复俄罗斯方块和天气。

**样式**字段是面板时钟的编号（默认 7；其他编号请手动尝试）。如果在 ESP32 显示俄罗斯方块时断电，面板会停留在最后一张图像：想让它显示时钟，请先设置“始终使用面板时钟”。

![面板时钟卡片](docs/scheda-orologio-pannello.png)

### 更新固件

**固件更新**卡片显示已安装的版本，并每 6 小时（以及开机后 60 秒）自动检查是否有新版本；未经你同意绝不会安装。

1. 点击**检查更新**（或等待自动检查）。
2. 如果有新版本，会出现**安装版本 X.Y.Z**：点击它，期间不要关闭开发板。
3. 开发板下载文件后自动重启并重新连接面板；约 30 秒后刷新页面。设置会保留。

![固件更新卡片](docs/scheda-aggiornamento.png)

### 回退到旧版本

旧版本位于 [`web/firmware/archivio`](web/firmware/archivio/) 文件夹。从 GitHub 下载你需要的文件（打开文件并点击 *Download raw file*），然后在**固件更新**卡片中展开**或自己选择文件**，选择 `.bin` 并点击上传按钮。开发板会以该版本重启。

| 版本 | 文件 | 更新内容 |
|---|---|---|
| 1.7.22 | [BKLightClock-1.7.22.bin](web/firmware/archivio/BKLightClock-1.7.22.bin) | 新的 bancolab70 GitHub 地址，更新检查增加超时（1.7.26 中：面板可克隆或合并并保持同步，两块面板专用页面，可关闭预报） |
| 1.7.21 | [BKLightClock-1.7.21.bin](web/firmware/archivio/BKLightClock-1.7.21.bin) | 网页中列出 GitHub 版本，内存不足时也可更新（1.7.22 中：新的 bancolab70 GitHub 地址，更新检查增加超时） |
| 1.7.18 | [BKLightClock-1.7.18.bin](web/firmware/archivio/BKLightClock-1.7.18.bin) | 用电半圆内显示背景色（1.7.21：网页中可选择 GitHub 版本，内存不足时也能更新） |
| 1.7.17 | [BKLightClock-1.7.17.bin](web/firmware/archivio/BKLightClock-1.7.17.bin) | 超限报警和可调时间（1.7.18：半圆未填充部分显示背景色） |
| 1.7.2 | [BKLightClock-1.7.2.bin](web/firmware/archivio/BKLightClock-1.7.2.bin) | 用电页面改为半圆、波形和当日 kWh（1.7.17 增加超限报警、可调时间、清晰波形） |
| 1.7.1 | [BKLightClock-1.7.1.bin](web/firmware/archivio/BKLightClock-1.7.1.bin) | 修复用电仪表的颜色（1.7.2 把圆形改为半圆，加入波形和当日 kWh） |
| 1.7.0 | [BKLightClock-1.7.0.bin](web/firmware/archivio/BKLightClock-1.7.0.bin) | Home Assistant、用电量、Alexa、RGB LED（用电仪表的渐变颜色有误：已在 1.7.1 修复） |
| 1.3.3 | [BKLightClock-1.3.3.bin](web/firmware/archivio/BKLightClock-1.3.3.bin) | Wi-Fi 更稳定：选择信号最好的接入点，不再因路由器检查而重启 |
| 1.3.1 | [BKLightClock-1.3.1.bin](web/firmware/archivio/BKLightClock-1.3.1.bin) | 网页中的样式缩略图和模拟 |
| 1.3.0 | [BKLightClock-1.3.0.bin](web/firmware/archivio/BKLightClock-1.3.0.bin) | 7 种时钟样式，可自定义字体和颜色 |
| 1.2.1 | [BKLightClock-1.2.1.bin](web/firmware/archivio/BKLightClock-1.2.1.bin) | 预报中的动态图标 |
| 1.2.0 | [BKLightClock-1.2.0.bin](web/firmware/archivio/BKLightClock-1.2.0.bin) | 4 天预报 |
| 1.1.0 | [BKLightClock-1.1.0.bin](web/firmware/archivio/BKLightClock-1.1.0.bin) | 浏览器更新、面板时钟、连接时同步真实时间 |

注意：请使用 `BKLightClock-*.bin` 文件（仅程序），不要使用 `bk-light-clock-esp32s3.bin`，它是浏览器安装器用的合并文件。归档中的所有版本都带有更新页面，因此可以在浏览器中在它们之间切换。如果旧版本不认识新的设置，会忽略它，其余功能继续正常工作。

## 从源码编译（Arduino IDE）

文件夹 `BKLightClock/`（代码在 `app.cpp`、`pages.h` 和 `HaPage.h` 中，后者是 Home Assistant 页面）。

- **Espressif esp32 内核 2.0.17**，开发板 **ESP32S3 Dev Module**
- USB CDC On Boot：*Enabled*；Flash 16 MB；分区 *16M Flash (3MB APP/9.9MB FATFS)*；PSRAM *OPI PSRAM*；上传速度 921600
- 库：WiFiManager (tzapu)、ArduinoJson，以及内核自带的库（BLE、FFat、ESPmDNS…）
- 如果开发板的 Flash/PSRAM 较小，请调整分区和 PSRAM 选项。

## 面板协议

面板提供服务 `0000fa02-…`（写入）和通知 `0000fa03-…`。握手 `08 00 01 80 HH MM SS 00`（带当前时间）/ `04 00 05 80` 之后，每一帧是一张 32×32 的 PNG（15 字节带 CRC 的头），分块发送；固件每 3 秒重发一次，否则面板会回到自己的动画。面板时钟的命令是 `0B 00 06 01 <样式> 01 01 <年> <月> <日> <星期> 00`，在握手时间之后发送。

## ☕ 请我喝杯咖啡

非商业使用完全免费。如果你喜欢这个项目并想支持它，可以通过 PayPal（postamiaok@gmail.com）请我喝杯咖啡：[☕ 请我喝杯咖啡](https://www.paypal.com/donate/?business=postamiaok%40gmail.com&no_recurring=0&item_name=Offrimi+un+caff%C3%A8+-+B.K.+Light+Clock&currency_code=EUR)。这是自愿的捐赠，不会改变许可条款。

## 许可

个人、业余、学习及其他非商业用途免费（[PolyForm Noncommercial 1.0.0](LICENSE)）。如果要把它放进你销售的产品中，需要商业许可：**每售出一件产品 1.00 美元**，见 [COMMERCIAL.md](COMMERCIAL.md)。联系方式：bancolab70@gmail.com。第三方声明见 [NOTICE.md](NOTICE.md)。

## 致谢

天气数据：[Open-Meteo.com](https://open-meteo.com/)。灵感来自 Brian Lough 的 WifiTetrisClock。
