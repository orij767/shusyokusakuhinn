//#include <DirectXMath.h>
#include "math.h"
#include "SceneBurstVectoe.h"
#include "Geometory.h"
#include "DebugLog.h"
#include "Ball.h"

using namespace DirectX;
using namespace DirectX::SimpleMath;
SceneBurstVectoe::SceneBurstVectoe()
	: m_time(0.0f), m_speed(1.0f), m_restitution(1.0f)
{
}


void SceneBurstVectoe::Init()
{
	Ball b1 = Ball(XMFLOAT3(-10.0f, 0.0f, 0.0f));
	b1.m_speedVec = (XMFLOAT3(5.0f, 0.0f, 0.0f));
	b1.SetColor(XMFLOAT4(1.0f, 0.0f, 0.0f, 1.0f));
	m_Balls.push_back(b1);

	Ball b2 = Ball(XMFLOAT3(10.0f, 0.0f, 0.0f));
	b2.m_speedVec = (XMFLOAT3(-5.0f, 0.0f, 0.0f));
	b2.SetColor(XMFLOAT4(0.0f, 1.0f, 0.0f, 1.0f));
	m_Balls.push_back(b2);

	Ball b3 = Ball(XMFLOAT3(-5.0f, 0.0f, 10.0f));
	b3.m_speedVec = (XMFLOAT3(3.0f, 0.0f, -5.0f));
	m_Balls.push_back(b3);
}
void SceneBurstVectoe::Uninit()
{

}
void SceneBurstVectoe::Update(float tick)
{
	m_time += tick;

	// ボール更新
	for (auto& b : m_Balls)
	{
		b.Update(tick);
	}

	// 衝突判定と衝突処理
	for (int i = 0; i < (int)m_Balls.size(); ++i)
	{
		for (int j = i + 1; j < (int)m_Balls.size(); ++j)
		{
			m_Balls[i].HitSphere(m_Balls[j]);
		}
	}
	// ----------------------------------------------------------------------------------
}
void SceneBurstVectoe::Draw()
{
	for (int i = 0; i < m_Balls.size(); i++)
	{
		m_Balls[i].Drow();
	}
}
