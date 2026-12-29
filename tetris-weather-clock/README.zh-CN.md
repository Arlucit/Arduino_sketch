[Italiano](README.md) · [English](README.en.md) · **简体中文**

> 本文为中文翻译，仅供参考，如有出入以意大利语和英语版本为准。网页界面截图为意大利语。

# Tetris Weather Clock

适用于 **ESP32 WROOM** 和 **64×32 HUB75** 面板的俄罗斯方块时钟，带动态天气。

**[➡ 安装页面](https://bancolab70.github.io/ESP32_sketch/tetris-weather-clock/web/)** — 在电脑上使用 Chrome 或 Edge，并通过 USB 连接 ESP32。

- **大号时间**：数字高 28 像素、宽 12 像素，笔画粗（3×7 的 4 像素方块网格），由真实的俄罗斯方块组成，每块颜色鲜艳各不相同（红、橙、黄、绿、青、蓝、紫），立体感强。方块一个个落下，下落时旋转并左右移动，堆叠成数字。数字变化时，旧方块会掉出面板。
- **滚动**：页面之间从右向左滚动切换；速度可在网页中调节（约 1.6 秒到 0.2 秒）。
- **小号天气**：顶部显示城市和国家名称（过长时滚动），动态图标（旋转的太阳、月亮和星星、云、雨、雪、雷暴、雾），彩色温度计和水滴，用小字体显示温度和湿度。
- **3 天预报**：对你选择的每个城市（网页中的“3 天：是/否”开关）显示一个屏幕，包含今天、明天和后天：星期缩写、图标、带 % 的湿度、最高/最低温度、城市名称和该城市的**当地时间**。不会取代今天的天气，今天的天气始终显示。
- **速度可调**：在网页中设置（1–10），“保存并重播动画”按钮可立即看到效果。
- **多个城市**：第一个显示大号时间 + 天气；从第二个起，每个城市只有一个屏幕，显示天气和当地时间（最多 6 个，可在网页中添加/删除/设为主城市）。
- **滚动消息**：文字页面（颜色、小/大字号），最多 6 条，在网页中管理。
- 可在网页中调节的速度：方块下落、页面之间的滚动、消息。
- 网页设置页面：城市、消息、°C/°F、12/24 小时制、亮度（也可用 LDR 自动调节，并可设定夜间时段）、各屏幕的停留时间。
- 可用手机配置 Wi-Fi（强制门户），代码中不含密码。
- **在网页中更换 Wi-Fi 网络**：“搜索网络”，选择网络（或输入隐藏网络），输入密码，“连接”。如果新网络在 15 秒内没有响应，显示屏会恢复之前的网络。
- 通过 NTP 获取时间，时区和夏令时跟随所选城市。
- **5 种语言**（italiano、English、español、français、Deutsch）：首次启动时在 Wi-Fi 门户的菜单中选择，之后可随时在网页中更改。网页文字、天气状况和城市名称（以所选语言返回）都会随之改变。
- **在网页中重启**（不丢失 Wi-Fi）以及**应急热点** `TetrisClock`（密码 `tetrisclock`，地址 `192.168.4.1`），可在网页中开启；如果家里的 Wi-Fi 缺失超过一分钟，会自动开启。
- 压缩的网页和多连接 HTTP 服务器，响应迅速；顶部显示响应时间和剩余内存。
- **另有 8 种时钟样式**（除俄罗斯方块外，它仍是样式 0）：大号数字、七段、带秒、指针式、简约、小指针式、全屏和 **Tetris 天气**（见下）。在网页中通过缩略图和实时模拟选择，有 4 种字体和自定义颜色。
- **Tetris 天气（样式 8）**：彩色时间，顶部显示**城市名称**（过长时滚动），当前图标和温度，**每秒落下一个新方块**，方块堆自行填满和清空，另有三列显示**今天、明天和后天**（星期名称使用所选语言，图标和温度）。在网页中选择，带动态预览。

  ![Tetris 天气](docs/pannello-tetris-meteo.gif)
- 消息中的**表情和图片**，也支持 GIF 动图（每帧时间、滚动或固定），网页中有动态预览；消息可以编辑。
- 彩色**背景**，亮度独立。
- **实时画面** `http://tetrisclock.local/live`：在显示器或手机上查看动态面板（点击进入全屏；打开期间会占用一些内存）。
- **浏览器更新（OTA）**：网页会自动在 GitHub 上检查新版本，一键安装；也可以手动上传 `.bin` 文件。
- **更稳定的 Wi-Fi**：连接信号最好的接入点。
- 一键浏览器安装（ESP Web Tools）。

## 效果展示

![面板演示](docs/demo-pannello.gif)

**[▶ 完整演示视频（面板 + 网页界面）](docs/demo.mp4)** — 对固件绘图的忠实模拟，不是真实面板的录像。

图片是固件绘图的忠实还原（相同的字体、位置和颜色）；在真实面板上，颜色取决于型号。网页中的数据为示例。

| 时间 | 天气（主城市） |
|---|---|
| ![时间](docs/pannello-time.png) | ![天气](docs/pannello-weather.png) |

| 雨 | 其他城市：天气和时间 |
|---|---|
| ![雨](docs/pannello-rain.png) | ![城市](docs/pannello-city.png) |

| 滚动消息（大号） |
|---|
| ![消息](docs/pannello-msg.png) |

### 页面和轮播顺序

1. 大号**时间**（方块下落）
2. 第一个城市的**天气**
3. 第一个城市的 **3 天预报**（如已开启）
4. **其他城市**，每个一页，显示天气和当地时间，随后是其预报（如已开启）
5. 滚动**消息**，每页一条

![3 天预报](docs/pannello-previsioni.png)

### 网页界面（`http://tetrisclock.local`，或从热点访问 `http://192.168.4.1`）

![网页界面](docs/interfaccia-web.png)

在该页面可管理：城市（添加、删除、设为主城市、每个城市的 3 天预报是/否）、消息（文字、颜色、大小）、单位和时间格式、按时段的日间和夜间亮度、下落速度、页面之间和消息的滚动速度、页面停留时间、Wi-Fi 网络、应急热点（开/关）以及开发板重启。

## 用电、Home Assistant 和 Alexa（1.5.0 起）

- **实时用电**：轮播中的一个页面用大号数字显示千瓦数，下方是分段条（绿、琥珀、红）和今日千瓦时。只有 Home Assistant 持续发送数据时才显示（数据有效期 90 秒）；功率超过限值的 85% 时，该页面会插到最前面。
- **电表限值**：白天 3.3 kW，23:30 至 07:00、周日和意大利公共假日（含复活节星期一）为 6 kW。可在 `http://tetrisclock.local/ha` 修改。
- **超限报警**（1.5.3 起）：功率超过当前限值时，用电页面固定 1 分钟，黑色背景上红色边框和数字在白色与彩色之间闪烁；随后继续轮播，如果功率仍超限，1 分钟后再次报警。
- **可调时间和波形**（1.5.4 起）：在 `/ha` 页面设置用电页面的停留秒数（3-120）以及超过限值 85% 时的秒数；左下角有随用电量变高的正弦波滚动。
- **网络检测**（1.5.3 起）：开发板会自行检查 Wi-Fi 是否正常；如果网络卡死，会重新连接路由器（最后手段是重启），用电数据无需人工干预即可恢复。
- **Home Assistant**：`/ha` 页面会生成 YAML 配置包，复制到 `/config/packages/tetrisclock.yaml` 即可（带亮度的灯、时钟样式、黄色滚动消息、重启、用电数据推送）。接口：`/api/ha/power`（POST `w`、`kwh`）、`/api/ha/cmd`（POST `on`、`br`、`style`、`msg`）、`/api/ha/state`、`/api/ha/limits`。
- **Alexa**：开发板显示为两盏 Philips Hue 灯（“Orologio Tetris”控制开关和亮度，“Stile Tetris”的亮度用于选择样式）。无需订阅：“Alexa，发现设备”。名称可在 `/ha` 修改。
- OTA 更新仍然可用（已在开启 Alexa 的情况下验证版本检查）。

## 引脚（ESP32-Trinity）

![ESP32 WROOM → HUB75 接线图](docs/schema-collegamento.png)

| 信号 | GPIO | 信号 | GPIO |
|---|---|---|---|
| R1 | 25 | A | 23 |
| G1 | 26 | B | 19 |
| B1 | 27 | C | 5 |
| R2 | 14 | D | 17 |
| G2 | 12 | E | 18 |
| B2 | 13 | LAT | 4 |
| CLK | 16 | OE | 15 |

可选的 LDR 接 GPIO 35。信号接到面板的 **HUB75** 接口（16 针 IDC）；GPIO 35 仅为输入，需要带一个电阻的分压器。面板需单独使用 **5 V** 供电（高亮度时至少 2–4 A），并与 ESP32 共地。使用 ESP32-Trinity 板时接线已完成。要更改引脚，请修改 `src/main.cpp` 顶部的 `#define PIN_*`。

## 从浏览器自动安装

页面 `web/index.html` 通过 USB 一键安装固件（ESP Web Tools）。**双击打开无法使用**：浏览器会因为页面不是来自 `https://` 或 `http://localhost` 而将其拦截。有两种正确的打开方式：

**A. 在你的电脑上（需要 Python 3）**
1. 打开 `web` 文件夹。
2. Windows：双击 `avvia-installer.bat`。Mac/Linux：双击 `avvia-installer.command`（或在终端中运行 `./avvia-installer.command`）。
3. 会打开 `http://localhost:8000`：用 USB **数据线**连接 ESP32 并点击按钮。

**B. 通过 GitHub Pages 在线使用**
1. 在仓库中：*Settings → Pages → Build and deployment → Deploy from a branch*，分支 `master`，文件夹 `/ (root)`。
2. 一分钟后页面位于 `https://用户名.github.io/仓库名/tetris-weather-clock/web/`（本仓库为 https://bancolab70.github.io/ESP32_sketch/tetris-weather-clock/web/）。

要求：**电脑上的 Chrome 或 Edge**（Firefox、Safari 和手机不支持浏览器串口）以及互联网连接（库从 `unpkg.com` 下载）。如果端口没有出现，请安装 CP210x 或 CH340 驱动并更换数据线；如果一直停在“Connecting”，请按住 `BOOT`。安装会清除开发板的存储，首次启动时会出现带语言选择的 Wi-Fi 门户。

## 使用 Arduino IDE 编译（推荐）

文件夹 `TetrisWeatherClock/` 是现成的 sketch：用 **File > Open** 打开 `TetrisWeatherClock.ino`（两个 `.h` 文件必须在同一文件夹中）。

1. **ESP32 内核**：*Tools > Board > Boards Manager*，安装 **esp32 by Espressif Systems**（推荐 2.0.17；如果使用 3.x 并出现 I2S 引脚错误，请退回 2.0.17）。如果缺少 URL：*File > Preferences > Additional boards manager URLs* 填入 `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. **库**（*Tools > Manage Libraries*）：`ESP32 HUB75 LED MATRIX PANEL DMA Display`（mrcodetastic，3.0.x）、`Adafruit GFX Library`（接受依赖项，如 BusIO）、`WiFiManager`（tzapu，2.0.17）、`ArduinoJson`（7.x）。
3. **开发板**：*ESP32 Dev Module*。**Partition Scheme**：*Default 4MB with spiffs*。**Upload Speed** 115200（921600 时可能出现“Unable to verify flash chip connection”）。
4. 点击**上传**。如果停在“Connecting...”，请按住 ESP32 上的 BOOT。
5. 浏览器安装页面所用：*Sketch > Export compiled binary*；`build` 文件夹中的 bootloader、分区表和应用是分开的（内核 2.0.17 没有 `.merged.bin` 文件）：`web/firmware/tetris-clock.bin` 已是合并镜像（bootloader 0x1000，分区表 0x8000，应用 0x10000），使用 esp32 内核 2.0.17 和 HUB75 3.0.10 编译。

## 手动编译（PlatformIO，备选）

```
pio run -t upload
```

## 首次启动

1. 连接 Wi-Fi 网络 `TetrisClock`（会打开门户；否则访问 `192.168.4.1`），选择你的网络，并在“Lingua / Language”菜单中选择**语言**。
2. 显示屏会滚动显示设置地址。打开 `http://tetrisclock.local`（或该 IP）并设置城市。

## 如果一直停在“NTP Sync”

开发板需要互联网来获取时间（NTP）和天气。如果所连接的 Wi-Fi 没有互联网或拦截了 DNS，显示屏会停在“NTP Sync”。要查看原因，请以 9600 波特率打开串口监视器：`[WiFi]` 显示 IP、路由器和 DNS；`[DNS] ... r=0` 表示名称无法解析（是网络的问题，不是开发板的问题）。请把开发板连接到有互联网的网络（“重置 Wi-Fi”按钮或热点）。

## 代码结构

- `src/main.cpp`：显示、天气、Wi-Fi、网页 API
- `src/FastServer.h`：基于 `esp_http_server` 的小型 HTTP 服务器（多连接并行，TCP_NODELAY）
- `src/ui.html`：网页源码；`src/WebUI.h` 是嵌入固件的压缩（gzip）版本。每次修改后需重新生成头文件（命令见意大利语 README）。
- `src/TetrisEngine.h`：方块引擎（无依赖）。它把每个数字拆分成方块，预先计算并验证每个方块的路径（旋转、移动、下落），再逐帧回放
- `src/TextUtil.h`：去掉城市名称中的重音符号（面板字体仅支持 ASCII）
- `tools/engine_test.cpp`：在电脑上测试引擎，无需开发板：`g++ -std=c++11 -Isrc tools/engine_test.cpp -o /tmp/engine_test && /tmp/engine_test`

## 代码中的调整项

- 速度：`main.cpp` 中 `tickMs()` 的每帧毫秒表
- 滚动时长：`main.cpp` 中 `trMs()` 的表；方块颜色：`main.cpp` 中的 `KC`
- 数字位置：`main.cpp` 中的 `SLOT_X`；数字形状：`TetrisEngine.h` 中的 `FONT`
- `DEFAULT_TZ`：在得知城市之前使用的时区
- 面板颜色错误或有干扰：在 `setupDisplay()` 中尝试 `mxconfig.clkphase = false;` 或 `mxconfig.driver = HUB75_I2S_CFG::FM6124;`
- 自动亮度：LDR 的读取间隔在 `updateBrightness()` 中

## 说明

- 12 小时制下时间位置不变（小时只有一位数字时，第一位留空），底部的青色小圆点表示下午（PM）。
- 天气来自 [Open-Meteo](https://open-meteo.com/)（无需 API 密钥）：是城市的数据，而非本地传感器的数据。
- HTTPS 请求不验证证书（`setInsecure()`）：对公开的天气数据来说没问题。

## 版本

旧版本在 [`web/firmware/archivio`](web/firmware/archivio/) 中。

| 版本 | 更新内容 |
|---|---|
| 1.5.6 | 更新使用新的 GitHub 地址（bancolab70），更新检查增加超时，不再卡在“检查中”。如果开发板是旧版本，需通过 USB 安装一次 |
| 1.5.5 | 网页中列出 GitHub 版本，可直接选择安装，无需下载文件。可从 1.3.0 进行 OTA 更新 |
| 1.5.4 | 用电页面时间可在网页调整，并在用电页面加入流动波形。可从 1.5.0 通过 OTA 更新 |
| 1.5.3 | 超限报警（页面固定 1 分钟，黑底红色闪烁边框）和防止 Wi-Fi 卡死的网络检测。可从 1.5.0 通过 OTA 更新 |
| 1.5.0 | 面板实时显示用电（千瓦、分段条、千瓦时）、3.3/6 kW 电表限值、`/ha` 页面提供 Home Assistant 配置包（灯、样式、消息、重启）以及 Alexa（两盏 Hue 灯）。可从 1.4.0 通过 OTA 更新 |
| 1.4.0 | 新时钟样式 8“Tetris 天气”：每秒落下方块，显示城市名称、天气和 3 天预报，网页中有动态预览。可从 1.3.0 通过 OTA 更新 |
| 1.3.0 | 消息中的表情、图片和 GIF 动图，消息编辑和预览，背景颜色，`/live` 实时画面。新分区方案（应用 1.5 MB，图片 896 KB） |
| 1.2.0 | 7 种时钟样式，浏览器 OTA 更新，连接信号最好的 Wi-Fi。“Minimal SPIFFS”分区方案（支持 OTA） |
| 1.1.0 | 早期版本（只能通过 USB 更新） |

## 许可

非商业使用免费（[PolyForm Noncommercial 1.0.0](LICENSE)）。若要放入你销售的产品中，需要商业许可：**每售出一件产品 1.00 美元**，见 [COMMERCIAL.md](COMMERCIAL.md)（联系：bancolab70@gmail.com）。第三方声明见 [NOTICE.md](NOTICE.md)。

## ☕ 请我喝杯咖啡

如果你喜欢这个项目，可以通过 PayPal（postamiaok@gmail.com）请我喝杯咖啡：[☕ 请我喝杯咖啡](https://www.paypal.com/donate/?business=postamiaok%40gmail.com&no_recurring=0&item_name=Offrimi+un+caff%C3%A8+-+Tetris+Weather+Clock&currency_code=EUR)。这是自愿的捐赠，不会改变许可条款。
