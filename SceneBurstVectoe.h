#ifndef __SCENE_BURST_VECTOR_H__
#define __SCENE_BURST_VECTOR_H__

#include "SceneBase.hpp"
#include "Ball.h"
#include <vector>

struct BallEx
{
	Ball  ball;
	int   generation;   // 世代（0=元ボール, 1=1回分裂, 2=2回分裂…）
};
class SceneBurstVectoe : public SceneBase
{
public:
	void Init();
	void Uninit();
	void Update(float tick);
	void Draw();

	SceneBurstVectoe();
private:

	float m_time = 5.0f;
	float m_speed = 1.0f;

	float m_restitution = 1.0f;	// 反発係数
		//std::vector<BallEx> m_Balls;
	std::vector<Ball> m_Balls;
};

#endif // __SCENE_BURST_VECTOR_H___