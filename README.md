# 智能储物柜 · 从柜端采集到网页预警

[![Offline checks](https://github.com/202341052062/stm32-smart-cabinet/actions/workflows/check.yml/badge.svg)](https://github.com/202341052062/stm32-smart-cabinet/actions/workflows/check.yml)　[项目图片与介绍](https://wangnan-robotics.partedtomato.chatgpt.site/#project-cabinet) · [全部项目](https://github.com/202341052062/robotics-portfolio)

**综合实训课程设计**　STM32 / ESP32 / RFID / Web 监控

把环境监测、刷卡门禁和视频查看集中在一个网页里。即使没有打开网页，柜端也会独立判断异常。

我把传感器读数、柜门状态和报警来源接入监控页面，并用 C 和 Python 联测遥测数据。图集中网页由课程原界面加载演示数据，未连接现场设备。

## 本地演示

在仓库根目录使用 Python 3.10 或以上版本，仅依赖标准库。

```sh
python -B demo.py
```

一条坏行之后，接收器能从两次读取的字节中还原下一条记录。输出评分 55、等级 1、来源 6，对应图中的振动预警。

[C 评分函数](cabinet/fuzzy.c) · [串口解析](cabinet/stream.py) · [分级边界](cabinet/check_fixture.py) · [实现说明与实验边界](cabinet/README.md)

完整验证还需 C11 编译器。Linux 运行 `python3 -B verify.py --cc gcc`，Windows 在 Visual Studio 开发者命令提示符运行 `python -B verify.py --cc cl`。

## 原型与设计

STM32 汇总温湿度、烟雾、门磁和刷卡状态，计算风险等级。ESP32 把串口数据呈现在网页上，ESP32-CAM 单独处理抓拍和视频流。

<table>
<tr><td colspan="2" align="center"><img alt="硬件接线" src="images/cabinet.webp" width="670"><br><b>硬件接线</b><br>主控板在中央，门磁、读卡器和环境传感器分布在周围。</td></tr>
<tr><td width="50%" valign="top"><img alt="Web 监控" src="images/cabinet-2.webp" width="400"><br><b>Web 监控</b><br>原版网页加载模拟读数与示例卡号。振动触发预警，页面显示评分 55 及对应的锁和风扇状态。</td><td width="50%" valign="top"><img alt="历史趋势" src="images/cabinet-3.webp" width="400"><br><b>历史趋势</b><br>在同一条时间轴上对照温湿度、气体读数和风险变化。点击原网页中的图例可以单独查看某条曲线。</td></tr>
<tr><td width="50%" valign="top"><img alt="门磁与读卡器" src="images/cabinet-4.webp" width="400"><br><b>门磁与读卡器</b><br>门磁负责判断门是否打开，读卡器负责判断是否获得授权。这是两个独立输入。</td><td width="50%" valign="top"><img alt="环境读数" src="images/cabinet-5.webp" width="400"><br><b>环境读数</b><br>课程报告中的网页局部，左侧显示温湿度，右侧显示两路气体读数。</td></tr>
</table>

课程原型仅用于教学展示，未进行工业安全认证。

程序使用合成输入验证局部逻辑，实际设备效果需要单独测试。图中的原型由项目团队完成，作品集整理阶段补充了演示和测试。
