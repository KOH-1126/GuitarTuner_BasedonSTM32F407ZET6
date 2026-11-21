# STM32F407 音高识别调音器
[中文](#chinese) | [English](#english)

<a id="chinese"></a>

一个基于 STM32F407 的独立调音器：麦克风采集声音，单片机在本地完成频谱分析和基频估计，再通过串口屏显示音名、八度和音高偏差。项目覆盖从音频采样、嵌入式信号处理到交互界面的完整链路。

## 效果展示

### 硬件总览

<img src="show/all.jpg" alt="STM32F407 开发板、麦克风模块和串口屏的硬件连接总览" width="700">

图中展示了 STM32F407 开发板、麦克风模块和串口屏的实物连接。

### 调音演示

| 开机初始化 | 实时调音 |
| --- | --- |
| <img src="show/initializing.jpg" alt="开机采集环境噪声并设置阈值" width="300"> | <img src="show/tunning.jpg" alt="调音器识别 D4 并显示音准" width="300"> |
| 启动时采集环境背景，自动设置本次运行的检测阈值。 | 识别音名和八度，用五个指示点提示偏低、准确或偏高。 |

<img src="show/tunning-preview.gif" alt="调音器识别音符的动态演示" width="320">

[观看完整演示视频](show/tunning.mp4)

## 功能与参数

- **实时音高识别**：识别约 **70–450 Hz** 范围内的单音，按十二平均律映射到音名与八度，以 **A4 = 440 Hz** 为基准计算音分（cent）偏差。
- **音准提示**：串口屏显示音名、升号、八度以及五级偏差指示；与最近音符相差小于 **10 cent** 时点亮中间指示点，较大偏差按 **10 / 30 cent** 分级。
- **开机环境标定**：在启动后的约 0.5、1.0、1.5、2.0 秒分别取一帧的 HPS 峰值，以四次均值的 **2.4 倍**设定检测阈值；低于阈值时抑制音高输出。
- **定时采样与缓冲**：TIM3 以 **4 kHz** 触发 12 位 ADC1，DMA 循环采集，每帧 **1024 点**，一帧时长 **256 ms**；DMA 完成回调将采集帧复制到处理缓冲区，主循环负责运算，并记录缓冲区占用导致的丢帧次数。

> 识别范围和指示阈值是当前固件的配置，不代表经过全频段精度标定后的性能指标；复杂和弦、强背景噪声下的结果也未在此宣称保证。

## 系统架构

```mermaid
flowchart TD
    A["麦克风及模拟前端"] --> B["PA4 / ADC1"]
    B --> C["TIM3 触发采样 + DMA 循环缓冲"]
    C --> D["帧交接与环境阈值标定"]
    D --> E["去直流 → Hamming 窗 → Q15 FFT"]
    E --> F["加权 HPS → 峰值插值"]
    F --> G["音名 / 音分偏差"]
    G --> H["USART6 → 串口屏"]
    E -. "调试数据（需启用）" .-> I["USART3 → PC / MATLAB"]
```

| 层次 | 具体实现 |
| --- | --- |
| 硬件输入 | 麦克风模块的模拟输出接 **PA4（ADC1_IN4）**；TIM3 更新事件触发 ADC，DMA2 Stream0 循环搬运采样值。 |
| 帧调度 | DMA 写入缓冲区 A；满帧回调在处理缓冲区 B 空闲时复制一帧。主循环以 B 的状态位协调读取，忙碌时计数丢帧。 |
| 信号处理 | 去除采样均值、施加 Q15 Hamming 窗，使用 CMSIS-DSP 的 Q15 实数 FFT 得到幅度谱，再计算加权 HPS。 |
| 输出交互 | 主循环估计频率并转换为音符；**USART6（115200 baud）**向 TJC 串口屏发送页面和控件命令。**USART3（256000 baud）**留作串口调试。 |

### 一帧音频如何变成音符

1. **去直流与加窗**：从每个 ADC 采样值中减去这一帧的均值，再乘 Hamming 窗，减轻偏置与频谱泄漏。
2. **FFT 幅度谱**：对 1024 点采样做 Q15 实数 FFT。采样率 4000 Hz，对应频率间隔 $\Delta f = f_s/N = 3.90625\,\mathrm{Hz}$。
3. **基频搜索**：仅在 70–450 Hz 对应的频点上计算加权 HPS 分数，选最高分频点作为基频候选。
4. **有效性与细化**：将峰值分数与开机环境阈值比较。通过阈值后，以峰值及左右相邻分数做三点抛物线插值，估计频点之间的频率；未通过则输出“未检测到音符”。
5. **音符与屏幕**：相对于 A4 的音分为 $c=1200\log_2(f/440)$；选择最近的十二平均律音符，按照偏差更新串口屏指示点。

## HPS算法简述

下面的示意动画用一组虚构的频谱数据，展示为什么最高谱峰不一定是基频，以及本项目的加权 HPS 如何综合基频和谐波的幅值。

![HPS 算法通过比较基频及二、三次谐波找到真正基频的动画](show/hps-explained.gif)

乐器或人声的频谱中，**二次、三次谐波可能比基频更强**。如果只取 FFT 幅度最大的频点，容易把谐波误认成基频，导致音高高出一个八度等问题。HPS（Harmonic Product Spectrum，谐波乘积谱）利用候选基频及其整数倍频点同时出现的特征，为候选基频评分。

本项目固件采用的是 **对数域加权求和形式的 HPS**，而不是直接把整数幅度相乘。设 $M[k]$ 为 FFT 幅度谱，则实现中的分数为：

$$
S[k]=1.3\log_{10}(M[k]+1)
    +0.8\log_{10}(M[2k]+1)
    +0.2\log_{10}(M[3k]+1).
$$

其中 `+1` 避免零幅度取对数；三个权重对应基频、二次和三次谐波。把原本的乘积换成加权对数和，便于控制各次谐波的贡献，也避免直接连乘时数值范围快速扩大。搜索只在目标基频范围内进行，最后取 $\arg\max_k S[k]$。

峰值落在离散频点上时，固件还使用邻点插值：令 $\alpha=S[k-1]$、$\beta=S[k]$、$\gamma=S[k+1]$，则

$$
\delta=\frac{1}{2}\frac{\alpha-\gamma}{\alpha-2\beta+\gamma},
\qquad \hat f=(k+\delta)\frac{f_s}{N}.
$$

这一步用于细化频率估计；它不会改变 1024 点采样带来的观测时长，也不等同于经过实测验证的固定精度承诺。

## 开发与验证资料

固件由 **STM32CubeMX 配置外设 + CMake / GCC 构建**，信号处理使用 **CMSIS-DSP**。开发过程中还用 MATLAB / Simulink 搭建和观察过算法链路；这些资料保留在仓库中，方便对照实验过程。**Simulink 原型与当前固件的 HPS 权重、实现细节并不完全相同，以 `Core/Src/` 下的 C 实现为准。**

### Simulink 算法图

![Simulink 调音器算法框图](show/diagram.png)

[查看原始 PDF](show/diagram.pdf)

### A4 与 C4 的输出结果

| A4 | C4 |
| --- | --- |
| <img src="show/A4.png" alt="A4 输出值图" width="460"> | <img src="show/C4.png" alt="C4 输出值图" width="460"> |

## 仓库结构

| 路径 | 内容 |
| --- | --- |
| `Core/Src/main.c` | 外设初始化、DMA 帧交接、开机阈值标定、主循环和屏幕通信。 |
| `Core/Src/tuner_window.c` · `tuner_fft.c` · `tuner_hps.c` | Hamming 窗、CMSIS-DSP FFT、加权 HPS。 |
| `Core/Src/music.c` | 频率到音名与音分偏差的转换。 |
| `Core/Inc/` | 应用模块接口及采样参数。 |
| `IntegratedProduct_F407.ioc` · `cmake/` · `CMakeLists.txt` | CubeMX 外设配置与 ARM GCC 构建配置。 |
| `TJC_Screen/Screen.HMI` | TJC 串口屏界面工程。 |
| `Simulink_inLoopTest/` · `plot_fft_from_uart.m` | 算法原型、在环实验和串口频谱绘图脚本。 |
| `ReferenceFile/` · `show/` | 硬件参考资料与项目展示素材。 |

## 构建与运行

1. 安装 **CMake、Ninja 和 `arm-none-eabi` GCC**，确保工具在 `PATH` 中。使用仓库根目录的 CMake presets：

   ```bash
   cmake --preset Debug
   cmake --build --preset Debug
   ```

   构建输出位于 `build/Debug/`。需要较小体积的构建可将两处 `Debug` 改为 `Release`。

2. 使用适用于 STM32F407 的下载工具将构建产物烧录到 MCU；用 TJC 的屏幕开发工具将 [`Screen.HMI`](TJC_Screen/Screen.HMI) 对应界面下载到串口屏。
3. 将麦克风模块的模拟信号接到 **PA4**，并保证输入处于 ADC 的 **0–3.3 V** 范围；串口屏通信接 **PC6（USART6_TX）/ PC7（USART6_RX）**，共地。具体供电与电平连接请以所用模块的规格为准。
4. 上电时保持环境相对安静，等待初始化页面完成背景阈值采样，再输入单音开始调音。

`plot_fft_from_uart.m` 提供串口 **HPS 频谱**绘图脚本，但固件中的频谱串口输出目前处于注释状态；如需使用，应先启用相应调试输出，并修改脚本中的 COM 口。`Simulink_inLoopTest/` 是实验工程，不参与上述固件构建。

---

<a id="english"></a>

# STM32F407 Pitch Detection Tuner

[中文](#chinese) | [English](#english)

A standalone tuner built around an STM32F407. A microphone captures the audio; the microcontroller estimates its fundamental frequency and sends the detected note, octave, and tuning offset to a serial touch display. The project spans audio sampling, embedded signal processing, and the display interface.

## Demo

### Hardware overview

<img src="show/all.jpg" alt="Overall hardware setup with STM32F407 board, microphone module, and serial display" width="700">

The photo shows the STM32F407 development board, microphone module, and serial display connected together.

### Tuning demo

| Startup calibration | Live tuning |
| --- | --- |
| <img src="show/initializing.jpg" alt="Startup calibration screen" width="300"> | <img src="show/tunning.jpg" alt="Tuner detecting D4" width="300"> |
| The device measures the ambient noise floor on startup. | The screen shows the detected note and an indicator for flat, in tune, or sharp. |

<img src="show/tunning-preview.gif" alt="Short looping preview of live note detection" width="320">

[Watch the full demonstration video](show/tunning.mp4).

## Features and limits

- **Note detection:** searches for a single note at roughly **70–450 Hz**, maps its frequency to an equal-tempered note and octave, and computes its offset from the reference **A4 = 440 Hz** in cents.
- **Tuning display:** shows the note and a five-level tuning indicator. The center indicator is used within **10 cents**; larger errors are separated at **10 and 30 cents**.
- **Startup noise calibration:** samples the HPS peak at about **0.5, 1.0, 1.5, and 2.0 seconds** after startup, then sets the detection threshold to **2.4 times** their mean.
- **Timed sampling:** TIM3 triggers the 12-bit ADC1 at **4 kHz**. DMA collects **1024 samples per frame**, corresponding to **256 ms**. A completed frame is transferred to a processing buffer; the main loop performs the FFT and HPS calculations and tracks dropped frames when processing falls behind.

These are current firmware settings, not a claim of calibrated accuracy across the full range. Behavior under chords or strong background noise is not guaranteed here.

## System overview

```mermaid
flowchart TD
    A["Microphone and analog front end"] --> B["PA4 / ADC1"]
    B --> C["TIM3-triggered samples + DMA"]
    C --> D["Frame buffer and noise calibration"]
    D --> E["DC removal + Hamming + Q15 FFT"]
    E --> F["Weighted HPS + peak interpolation"]
    F --> G["Note and cents offset"]
    G --> H["USART6 to touch display"]
    E -. "Optional debugging data" .-> I["USART3 to PC / MATLAB"]
```

| Stage | Implementation |
| --- | --- |
| Sampling | The microphone module feeds **PA4 / ADC1_IN4**. TIM3 triggers ADC conversions, and DMA2 Stream0 stores the samples. |
| Frame handoff | DMA fills buffer A. On completion, its callback transfers a frame to buffer B, which the main loop reads via a state flag. Frames can be dropped when the loop is busy. |
| Signal processing | Subtract the frame mean, apply a Q15 Hamming window, run a CMSIS-DSP Q15 real FFT, and compute a weighted HPS score. |
| Output | The main loop sends display commands via **USART6 at 115200 baud**. **USART3 at 256000 baud** is available for debugging. |

### Processing one frame

1. Subtract the frame mean and apply a Hamming window to reduce DC bias and spectral leakage.
2. Compute the 1024-point Q15 real FFT. At 4 kHz, the bin spacing is $\Delta f=f_s/N=3.90625\,\mathrm{Hz}$.
3. Score candidate frequencies in the 70–450 Hz range using the weighted HPS and pick the highest score.
4. Reject a peak below the startup noise threshold. For an accepted peak, use a three-point parabolic interpolation of neighboring HPS bins to refine the frequency estimate.
5. Map the frequency to a note and update the display. Relative to A4, the offset is $c=1200\log_2(f/440)$ cents.

## HPS algorithm at a glance

The animation uses **illustrative data**: the 220 Hz harmonic is stronger than the 110 Hz fundamental, so choosing the tallest FFT peak alone would select the wrong frequency. The weighted HPS examines each candidate alongside its second and third harmonics.

![English animation explaining how HPS identifies the fundamental using harmonics](show/hps-explained-en.gif)

The current firmware uses a **weighted sum of log magnitudes**, rather than multiplying the magnitudes directly. For an FFT magnitude spectrum $M[k]$, it computes

$$
S[k]=1.3\log_{10}(M[k]+1)
    +0.8\log_{10}(M[2k]+1)
    +0.2\log_{10}(M[3k]+1).
$$

Adding 1 makes the logarithm defined at zero. The three weights control the contributions of the candidate bin and its second and third harmonics. The firmware scores bins in its target range and selects $\arg\max_k S[k]$.

For the selected bin, it refines the discrete-bin estimate with neighboring scores $\alpha=S[k-1]$, $\beta=S[k]$, and $\gamma=S[k+1]$:

$$
\delta=\frac{1}{2}\frac{\alpha-\gamma}{\alpha-2\beta+\gamma},
\qquad \hat f=(k+\delta)\frac{f_s}{N}.
$$

Interpolation refines the estimate without changing the frame's 256 ms observation time. It does not by itself establish a measured accuracy guarantee.

## Development and validation material

The firmware uses STM32CubeMX-generated configuration, CMake/GCC for builds, and CMSIS-DSP for signal processing. The repository also contains a MATLAB/Simulink prototype and visualization files. **The Simulink prototype does not exactly match the current firmware's HPS weights or implementation; the C code in `Core/Src/` is authoritative.**

### Simulink algorithm diagram

![Simulink tuner algorithm diagram](show/diagram.png)

[View the original PDF](show/diagram.pdf).

### A4 and C4 output plots

| A4 | C4 |
| --- | --- |
| <img src="show/A4.png" alt="A4 output values" width="460"> | <img src="show/C4.png" alt="C4 output values" width="460"> |

## Repository layout

| Path | Purpose |
| --- | --- |
| `Core/Src/main.c` | Peripheral setup, DMA frame handoff, threshold calibration, processing loop, and display commands. |
| `Core/Src/tuner_window.c`, `tuner_fft.c`, `tuner_hps.c` | Hamming window, CMSIS-DSP FFT, and weighted HPS. |
| `Core/Src/music.c` | Frequency-to-note and tuning-offset conversion. |
| `Core/Inc/` | Application headers and interfaces. |
| `IntegratedProduct_F407.ioc`, `cmake/`, `CMakeLists.txt` | CubeMX configuration and ARM GCC build setup. |
| `TJC_Screen/Screen.HMI` | TJC serial display project. |
| `Simulink_inLoopTest/`, `plot_fft_from_uart.m` | Algorithm prototype, in-loop experiments, and spectrum plotting script. |
| `ReferenceFile/`, `show/` | Hardware references and README media. |

## Build and run

1. Install **CMake**, **Ninja**, and an `arm-none-eabi` GCC toolchain, and place them on `PATH`. Then use the repository's CMake presets:

   ```bash
   cmake --preset Debug
   cmake --build --preset Debug
   ```

   Build output goes to `build/Debug/`. Replace `Debug` with `Release` for the corresponding preset.
2. Flash the build to a compatible STM32F407 board. Load [`Screen.HMI`](TJC_Screen/Screen.HMI) onto the compatible TJC serial display using its development tools.
3. Connect the microphone module's analog output to **PA4** and keep the ADC input within **0–3.3 V**. Connect the display to **PC6 / USART6_TX** and **PC7 / USART6_RX**. Follow the actual board and module specifications for power and logic levels.
4. After power-up, wait for startup noise calibration to finish before testing with a single note.

`plot_fft_from_uart.m` contains a plotting script for the HPS spectrum. The firmware's spectrum transmission is currently commented out; enable the corresponding output and set the script's COM port before using it. `Simulink_inLoopTest/` is an experimental prototype, not the current production firmware.

[Back to Chinese / 返回中文版](#chinese)
