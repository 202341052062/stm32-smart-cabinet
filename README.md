# 智能储物柜 · 从柜端采集到网页预警

[![Offline checks](https://github.com/202341052062/stm32-smart-cabinet/actions/workflows/check.yml/badge.svg)](https://github.com/202341052062/stm32-smart-cabinet/actions/workflows/check.yml)　[项目图片与介绍](https://wangnan-robotics.partedtomato.chatgpt.site/#project-cabinet) · [全部项目](https://github.com/202341052062/robotics-portfolio)

**综合实训课程设计**　STM32 / ESP32 / RFID / Web 监控

把环境监测、刷卡门禁和视频查看集中在一个网页里。即使没有打开网页，柜端也会独立判断异常。

我把传感器读数、柜门状态和报警来源接入监控页面，并用 C 和 Python 联测遥测数据。图集中网页由课程原界面加载演示数据，未连接现场设备。

[打开 12 组柜端评分回放](https://wangnan-robotics.partedtomato.chatgpt.site/cabinet-replay.html) · [回放页源码](cabinet/monitor.html)

先切换第 9 和第 10 条，观察柜门同样打开时，闯入标志为何不同。再选第 11 条，看烟雾出现后主要来源如何变化。下载后也可直接用浏览器打开 `cabinet/monitor.html`。回放页为后续制作的只读演示，下方图集保留课程原界面。

## 本地演示

在仓库根目录使用 Python 3.10 或以上版本，仅依赖标准库。

```sh
python -B demo.py
```

第一条演示对应下方的 Web 监控截图。接收器跳过坏行，把分两次收到的数据拼回一条 **55 分的振动预警**。第二条记录同时出现烟雾和闯入，评分升至 90，页面需要把闯入标志和主要来源一起展示。

完整联测会把三种开门场景送入课程原工程的 C 评分函数，再逐字节核对串口记录。

| 模拟场景 | 门开 | 闯入标志 | 得分 | 主要来源 |
| --- | --- | --- | --- | --- |
| 刷卡授权后开门，已撤防 | 是 | 无 | 18 | 布防状态 |
| 布防期间异常开门 | 是 | 有 | 90 | 门磁 |
| 异常开门，烟雾读数同时达到 100 | 是 | 有 | 90 | 烟雾 |

最后一行中，烟雾和门磁分项并列最高。程序保留先遇到的烟雾分项，闯入规则仍将总分提高到 90。

[C 评分函数](cabinet/fuzzy.c) · [串口解析](cabinet/stream.py) · [字段解释](cabinet/telemetry.py) · [C 与 Python 联测](cabinet/check_fixture.py) · [实现说明与实验边界](cabinet/README.md)

完整验证还需 C11 编译器。Linux 运行 `python3 -B verify.py --cc gcc`，Windows 在 Visual Studio 开发者命令提示符运行 `python -B verify.py --cc cl`。

## 原型与设计

STM32 汇总温湿度、烟雾、门磁和刷卡状态，计算风险等级。ESP32 把串口数据呈现在网页上，ESP32-CAM 单独处理抓拍和视频流。

<table>
<tr><td colspan="2" align="center"><img alt="硬件接线" src="images/cabinet.webp" width="670"><br><b>硬件接线</b><br>主控板在中央，门磁、读卡器和环境传感器分布在周围。</td></tr>
<tr><td width="50%" valign="top"><img alt="Web 监控" src="images/cabinet-2.webp" width="400"><br><b>Web 监控</b><br>原版网页加载模拟读数与示例卡号。振动触发预警，页面显示评分 55 及对应的锁和风扇状态。</td><td width="50%" valign="top"><img alt="历史趋势" src="images/cabinet-3.webp" width="400"><br><b>历史趋势</b><br>在同一条时间轴上对照温湿度、气体读数和风险变化。点击原网页中的图例可以单独查看某条曲线。</td></tr>
<tr><td width="50%" valign="top"><img alt="门磁与读卡器" src="images/cabinet-4.webp" width="400"><br><b>门磁与读卡器</b><br>门磁负责判断门是否打开，读卡器负责判断是否获得授权。这是两个独立输入。</td><td width="50%" valign="top"><img alt="环境读数" src="images/cabinet-5.webp" width="400"><br><b>环境读数</b><br>课程报告中的网页局部，左侧显示温湿度，右侧显示两路气体读数。</td></tr>
</table>

课程原型仅用于教学展示，未进行工业安全认证。

图中为课程原型和 Web 界面。C 评分函数移植自课程工程，协议解析和联测为后续补充，输入均为人工构造。仓库不含设备凭据、真实刷卡记录或完整 Web 服务。
