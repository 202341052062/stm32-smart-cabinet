#include "fuzzy.h"
//////////////////////////////////////////////////////////////////////////////////
//多模态模糊综合评价 实现 (纯整数运算, 无浮点, 适配无FPU的STM32F1)
//详细算法说明见 fuzzy.h 顶部注释。
//////////////////////////////////////////////////////////////////////////////////

//==================== 可调参数 ====================
//---- 1) 层次分析法(AHP)求"模态层"基础权重 ----
//判断矩阵(1~9标度, 环境B1 / 安防B2 / 身份行为B3):
//         B1     B2     B3
//   B1     1     1/2     3
//   B2     2      1      4
//   B3    1/3    1/4     1
//方根法求权重: g=(1.1447, 2.0000, 0.4368) → 归一化 A=(0.320, 0.558, 0.122)
//一致性检验: λmax=3.018, CI=(λmax-n)/(n-1)=0.009, RI(n=3)=0.58
//            CR=CI/RI=0.016 < 0.10 → 判断矩阵一致性可接受
//故取 AHP 基础权重(环境/安防/身份, 和为100):
#define AHP_ENV		32
#define AHP_SEC		56
#define AHP_ID		12

//---- 2) 动态权重调节系数(×100): 随"布防/撤防"状态自适应 ----
//布防: 柜门已锁, 重点防入侵 → 安防模态权重自动升高
//撤防: 取放物品期间, 重点看环境与操作人身份 → 环境、身份模态权重升高
static const u8 s_mult_armed[3]  = {85,145,100};	//环境×0.85  安防×1.45  身份×1.00
static const u8 s_mult_disarm[3] = {125,70,135};	//环境×1.25  安防×0.70  身份×1.35
//归一化后的实际模态权重: 布防 → (22,68,10)   撤防 → (43,41,16)

//---- 3) 模态内权重(AHP + 工程修正, 每组和为100) ----
#define W_ENV_T		20		//环境-温度
#define W_ENV_H		15		//环境-湿度
#define W_ENV_S		35		//环境-烟雾(MQ-2)
#define W_ENV_A		30		//环境-空气质量(MQ-135)
#define W_SEC_D		50		//安防-门磁/非法闯入
#define W_SEC_V		30		//安防-震动
#define W_SEC_P		20		//安防-人体感应
#define W_ID_C		45		//身份-刷卡结果
#define W_ID_N		35		//身份-未授权刷卡次数
#define W_ID_A		20		//身份-布防状态

//"主因素突出型"折减系数(0~100): 短板因素折减后再与加权平均取大
#define FZ_K_MOD	90		//模态内
#define FZ_K_TOP	85		//模态间

//等级划分阈值(综合风险值)
#define FZ_TH_WARN		35		//≥35 预警
#define FZ_TH_DANGER	65		//≥65 险情

//风险度线性映射: 归一化偏差 d<=FZ_D0 视为正常(风险0), d>=FZ_D1 风险100
//d=100 表示恰好到达报警边界 → 风险度50(即"预警"隶属度峰值)
#define FZ_D0	55
#define FZ_D1	145
//==================================================

//---------------------- 归一化偏差 → 风险度 ----------------------
static u8 FzMap(s32 d)
{
	if(d <= FZ_D0)return 0;
	d = (d - FZ_D0) * 100 / (FZ_D1 - FZ_D0);
	if(d > 100)d = 100;
	return (u8)d;
}

//---------------------- 双边界型(温湿度) ----------------------
//安全区间[lo,hi]: d = |v-mid|*100/half
//  d=0 位于区间中心, d=100 恰好到达上/下限, d>100 越界
static u8 FzBand(s32 v,s32 lo,s32 hi)
{
	s32 mid,half,d;

	if(hi <= lo)return 0;
	mid  = (lo + hi) / 2;
	half = (hi - lo) / 2;
	if(half <= 0)return 0;

	d = v - mid;
	if(d < 0)d = -d;
	return FzMap(d * 100 / half);
}

//---------------------- 单边界型(气体浓度) ----------------------
//0~th 为安全区: d = v*100/th (d=100 恰好到达阈值)
static u8 FzGas(s32 v,s32 th)
{
	if(th <= 0)return 0;
	if(v < 0)v = 0;
	return FzMap(v * 100 / th);
}

//---------------------- 三角隶属函数 ----------------------
//风险度 r(0~100) → 三级隶属度 μ=(正常,预警,险情), 三者之和=100
//  r=0→(100,0,0)   r=50→(0,100,0)   r=100→(0,0,100)
static void FzMem(u8 r,u8 *m)
{
	if(r >= 50)
	{
		m[0] = 0;
		m[1] = (u8)((100 - r) * 2);
		m[2] = (u8)((r - 50) * 2);
	}
	else
	{
		m[0] = (u8)((50 - r) * 2);
		m[1] = (u8)(r * 2);
		m[2] = 0;
	}
}

//---------------------- 一级模糊综合(模态内) ----------------------
//加权平均型算子 M(·,+): B[j] = Σ w_i·μ_ij / Σ w_i
static void FzCompose(const u8 *r,const u8 *w,u8 n,u8 *B)
{
	u8 i,j,m[3];
	s32 acc[3];
	s32 ws = 0;

	for(j = 0;j < 3;j++)acc[j] = 0;
	for(i = 0;i < n;i++)
	{
		FzMem(r[i],m);
		for(j = 0;j < 3;j++)acc[j] += (s32)w[i] * m[j];
		ws += w[i];
	}
	if(ws <= 0){ B[0] = 100; B[1] = 0; B[2] = 0; return; }
	for(j = 0;j < 3;j++)B[j] = (u8)(acc[j] / ws);
}

//---------------------- 模态风险值(混合算子) ----------------------
//S = max( 隶属度重心去模糊值 , K1·max(r_i) )
//  前项=加权平均型(整体趋势), 后项=主因素突出型(短板效应)
static u8 FzModRisk(const u8 *B,const u8 *r,u8 n)
{
	u8 i,mx = 0;
	s32 sum,cen;

	sum = (s32)B[0] + B[1] + B[2];
	if(sum <= 0)cen = 0;
	else cen = ((s32)B[1] * 50 + (s32)B[2] * 100) / sum;

	for(i = 0;i < n;i++)if(r[i] > mx)mx = r[i];
	mx = (u8)((s32)mx * FZ_K_MOD / 100);

	return (cen > (s32)mx) ? (u8)cen : mx;
}

//---------------------- 多模态模糊综合评价主函数 ----------------------
void Fuzzy_Eval(const Fuzzy_Input *in,Fuzzy_Result *out)
{
	//模态内权重
	static const u8 w_env[4] = {W_ENV_T,W_ENV_H,W_ENV_S,W_ENV_A};
	static const u8 w_sec[3] = {W_SEC_D,W_SEC_V,W_SEC_P};
	static const u8 w_id[3]  = {W_ID_C,W_ID_N,W_ID_A};
	//单因素序号 → 风险来源编号
	static const u8 srcmap[10] =
	{
		FZ_SRC_TEMP,FZ_SRC_HUMI,FZ_SRC_SMOKE,FZ_SRC_AIRQ,
		FZ_SRC_DOOR,FZ_SRC_VIB,FZ_SRC_PIR,
		FZ_SRC_CARD,FZ_SRC_DENY,FZ_SRC_ARMED
	};

	u8 wm[3];					//模态层动态权重(AHP基础权重 × 布防/撤防调节)
	const u8 *mult;				//动态调节系数表指针
	u8 re[4],rs[3],ri[3];		//三大模态的单因素风险度
	u8 Be[3],Bs[3],Bi[3];		//三大模态的一级模糊综合结果
	s32 savg,smx,wsum;
	u8 i,mx,src,big;

	//---- 1) 单因素风险度(环境: 分段线性隶属映射) ----
	//温湿度无效时不计风险, 避免DHT11故障造成误报
	re[0] = in->env_valid ? FzBand(in->temp_x10,in->tlo,in->thi) : 0;
	re[1] = in->env_valid ? FzBand(in->humi,in->hlo,in->hhi) : 0;
	re[2] = FzGas(in->smoke,in->ms);
	re[3] = FzGas(in->airq,in->ma);

	//安防: 非法闯入为最高风险, 授权开门/门开/震动/人体按严重程度分级
	//注: "门开"要区分是否授权。早期把两者都记 40, 结果正常刷卡取物时(撤防权重
	//    43/41/16)算出来的综合风险恒为 34 —— 距预警阈值 35 只差 1 分, 任何一点
	//    环境波动(湿度偏高、开门期间有人经过触发 PIR)就会让"正常操作"报预警。
	//    授权开门是正常使用行为, 本身不应产生安防风险, 故降到 15(仅表示"柜门
	//    敞着"的固有风险); 未授权开门仍是 40, 闯入仍是 100, 安全底线不变。
	rs[0] = in->intrusion ? 100 : (in->door ? (in->auth_door ? 15 : 40) : 0);
	rs[1] = in->vib ? 70 : 0;
	rs[2] = in->pir ? 45 : 0;

	//身份行为: 刷卡结果 + 近期未授权次数 + 布防状态
	ri[0] = (in->card == FZ_CARD_DENY) ? 80 :
	        (in->card == FZ_CARD_ERR)  ? 45 :
	        (in->card == FZ_CARD_OK)   ? 5  : 0;
	ri[1] = (in->deny_cnt == 0) ? 0  :
	        (in->deny_cnt == 1) ? 55 :
	        (in->deny_cnt == 2) ? 85 : 100;
	ri[2] = in->armed ? 0 : 25;

	//保存单因素风险度(供展示/调试)
	for(i = 0;i < 4;i++)out->fr[i]     = re[i];
	for(i = 0;i < 3;i++)out->fr[4 + i] = rs[i];
	for(i = 0;i < 3;i++)out->fr[7 + i] = ri[i];

	//---- 2) 一级模糊综合(模态内, 加权平均型) ----
	FzCompose(re,w_env,4,Be);
	FzCompose(rs,w_sec,3,Bs);
	FzCompose(ri,w_id,3,Bi);

	//---- 3) 模态风险值(混合算子) ----
	out->mod[0] = FzModRisk(Be,re,4);		//环境模态
	out->mod[1] = FzModRisk(Bs,rs,3);		//安防模态
	out->mod[2] = FzModRisk(Bi,ri,3);		//身份行为模态

	//---- 4) 模态层动态权重(AHP基础权重 × 布防/撤防调节 → 归一化) ----
	mult = in->armed ? s_mult_armed : s_mult_disarm;
	wm[0] = (u8)(AHP_ENV * mult[0] / 100);
	wm[1] = (u8)(AHP_SEC * mult[1] / 100);
	wm[2] = (u8)(AHP_ID  * mult[2] / 100);
	wsum  = (s32)wm[0] + wm[1] + wm[2];
	if(wsum <= 0)
	{
		wm[0] = 100; wm[1] = 0; wm[2] = 0;
	}
	else
	{
		for(i = 0;i < 3;i++)wm[i] = (u8)((s32)wm[i] * 100 / wsum);	//归一化到100
		//修正整数舍入误差: 余量补给权重最大的一项, 保证权重和恰为100
		big = 0;
		if(wm[1] > wm[big])big = 1;
		if(wm[2] > wm[big])big = 2;
		wsum = (s32)wm[0] + wm[1] + wm[2];
		if(wsum < 100)wm[big] += (u8)(100 - wsum);
		else if(wsum > 100 && wm[big] > (u8)(wsum - 100))wm[big] -= (u8)(wsum - 100);
	}
	for(i = 0;i < 3;i++)out->w[i] = wm[i];	//记录本次动态权重(便于观察/调试)

	//---- 5) 二级模糊综合(模态间, 混合算子) ----
	savg = 0;
	smx  = 0;
	for(i = 0;i < 3;i++)
	{
		savg += (s32)wm[i] * out->mod[i];
		if(out->mod[i] > smx)smx = out->mod[i];
	}
	savg /= 100;							//模态权重之和为100 → 加权平均
	smx   = smx * FZ_K_TOP / 100;			//主因素突出(短板)折减
	if(savg < smx)savg = smx;				//取大: 任一模态高风险即抬高整体风险
	if(savg > 100)savg = 100;

	//---- 6) 安全硬规则覆盖(只升不降, 保证安全底线) ----
	if(in->intrusion)						//非法闯入 → 直接险情
	{
		if(savg < 90)savg = 90;
	}
	else if(in->deny_cnt >= 2)				//多次未授权刷卡 → 险情
	{
		if(savg < 85)savg = 85;
	}
	else if(in->card == FZ_CARD_DENY)		//单次未授权刷卡 → 至少预警
	{
		if(savg < 60)savg = 60;
	}
	else if(in->vib)						//震动 → 至少预警
	{
		if(savg < 55)savg = 55;
	}

	out->risk = (u8)savg;

	//---- 7) 等级映射(风险值区间法) + 反算隶属度 ----
	if(out->risk >= FZ_TH_DANGER)     out->level = FZ_DANGER;
	else if(out->risk >= FZ_TH_WARN)  out->level = FZ_WARN;
	else                              out->level = FZ_NORMAL;
	FzMem(out->risk,out->mem);

	//---- 8) 主要风险来源(取单因素风险度最大者) ----
	mx  = 0;
	src = FZ_SRC_NONE;
	for(i = 0;i < 10;i++)
	{
		if(out->fr[i] > mx)
		{
			mx  = out->fr[i];
			src = srcmap[i];
		}
	}
	out->src = src;
}
