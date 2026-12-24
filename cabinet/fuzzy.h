#ifndef CABINET_FUZZY_H
#define CABINET_FUZZY_H
#include <stdint.h>
typedef uint8_t u8;
typedef int16_t s16;
typedef int32_t s32;
//////////////////////////////////////////////////////////////////////////////////
//多模态模糊综合评价 (Fuzzy Comprehensive Evaluation)
//
//  目标: 把"环境参数 / 安防状态 / 身份行为"三大模态的离散状态,
//        通过模糊隶属函数与二级模糊综合评判融合为一个综合风险值(0~100),
//        再映射为 正常 / 预警 / 险情 三级安全等级。
//
//  算法结构(二级模糊综合评判):
//    因素集 U = {温度, 湿度, 烟雾, 空气质量 | 门磁, 震动, 人体 | 刷卡, 未授权次数, 布防}
//    评语集 V = {正常, 预警, 险情}
//    1) 单因素评价: 先由分段线性隶属函数求各因素"风险度" r_i ∈[0,100],
//                   再用三角隶属函数 μ_j(r_i) 得到单因素隶属度向量;
//    2) 一级模糊综合(模态内): 加权平均型算子 M(·,+) → B_k = A_k ∘ R_k;
//    3) 模态风险值: 混合算子 = max( 隶属度重心去模糊值 , K1·max(r_i) )
//                   (加权平均型体现整体趋势, 主因素突出型体现"短板效应");
//    4) 二级模糊综合(模态间): 混合算子 = max( Σ A_k·S_k , K2·max(S_k) );
//       其中模态层权重 A_k 由 层次分析法(AHP) 确定基础权重,
//       再按"布防/撤防"状态动态调节:
//         布防 → 安防模态权重自动升高;
//         撤防 → 环境与身份行为模态权重升高;
//    5) 安全硬规则覆盖(只升不降): 非法闯入/多次未授权刷卡 等;
//    6) 等级映射: 风险值区间法 正常<35≤预警<65≤险情;
//    7) 由最终风险值反算隶属度 mem[], 保证显示自洽。
//
//  纯整数运算(无浮点), 适合无FPU的STM32F1。
//////////////////////////////////////////////////////////////////////////////////

//---------------------- 安全等级 ----------------------
#define FZ_NORMAL		0		//正常
#define FZ_WARN			1		//预警
#define FZ_DANGER		2		//险情

//---------------------- 风险来源(用于OLED给出针对性提示) ----------------------
#define FZ_SRC_NONE		0
#define FZ_SRC_TEMP		1		//温度
#define FZ_SRC_HUMI		2		//湿度
#define FZ_SRC_SMOKE	3		//MQ-2 烟雾
#define FZ_SRC_AIRQ		4		//MQ-135 空气质量
#define FZ_SRC_DOOR		5		//门磁/非法闯入
#define FZ_SRC_VIB		6		//震动
#define FZ_SRC_PIR		7		//人体感应
#define FZ_SRC_CARD		8		//刷卡结果
#define FZ_SRC_DENY		9		//未授权刷卡次数
#define FZ_SRC_ARMED	10		//布防状态

//---------------------- 刷卡结果(与 main.c 的 RFID_xxx 对应) ----------------------
#define FZ_CARD_NONE	0		//无卡
#define FZ_CARD_OK		1		//合法卡
#define FZ_CARD_DENY	2		//非法卡(未授权)
#define FZ_CARD_ERR		3		//读卡错误

//---------------------- 评价输入(三大模态) ----------------------
typedef struct
{
	//--- 环境模态 ---
	u8  env_valid;				//1=温湿度数据有效(无效时不计入风险, 避免误报)
	s16 temp_x10;				//温度 0.1℃
	s16 humi;					//湿度 %
	s16 smoke;					//MQ-2 浓度 0~100
	s16 airq;					//MQ-135 浓度 0~100
	s16 tlo,thi;				//温度安全区间 0.1℃
	s16 hlo,hhi;				//湿度安全区间 %
	s16 ms,ma;					//烟雾/空气 报警阈值 %
	//--- 安防模态 ---
	u8  door;					//门磁 1=门开
	u8  auth_door;				//1=本次开门是经授权的(合法刷卡/免报警窗口内), 见 fuzzy.c 说明
	u8  intrusion;				//1=非法闯入(布防状态下未授权开门)
	u8  vib;					//1=检测到震动(含保持期)
	u8  pir;					//1=检测到人体
	u8  armed;					//1=已布防
	//--- 身份行为模态 ---
	u8  card;					//最近一次刷卡结果 FZ_CARD_xxx
	u8  deny_cnt;				//近期未授权刷卡次数
}Fuzzy_Input;

//---------------------- 评价输出 ----------------------
typedef struct
{
	u8  risk;					//综合风险值 0~100
	u8  level;					//安全等级 FZ_NORMAL/FZ_WARN/FZ_DANGER
	u8  mem[3];					//隶属度(正常/预警/险情), 三者之和≈100
	u8  mod[3];					//三大模态风险值(环境/安防/身份)
	u8  w[3];					//本次实际使用的模态权重(动态, 和为100)
	u8  fr[10];					//十个单因素的风险度(便于调试/展示)
	u8  src;					//主要风险来源 FZ_SRC_xxx
}Fuzzy_Result;

//执行一次多模态模糊综合评价
void Fuzzy_Eval(const Fuzzy_Input *in,Fuzzy_Result *out);

#endif
