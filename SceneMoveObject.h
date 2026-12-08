#ifndef __SCENE_MOVEOBJECT_H__
#define __SCENE_MOVEOBJECT_H__

#include "SceneBase.hpp"
#include "Ball.h"
#include <vector>

class SceneMoveObject : public SceneBase
{
public:
	void Init();
	void Uninit();
	void Update(float tick);
	void Draw();
private:
	// 等速運動用（X方向）
	DirectX::SimpleMath::Vector3 uniformVelocity;
	DirectX::SimpleMath::Vector3 uniformPosition;

	// 等加速度運動用（Y方向）
	DirectX::SimpleMath::Vector3 acceleratedVelocity;
	DirectX::SimpleMath::Vector3 acceleratedPosition;
	DirectX::SimpleMath::Vector3 acceleration;

	// 水平投射用（Z方向）
	DirectX::SimpleMath::Vector3 projectileVelocity;
	DirectX::SimpleMath::Vector3 projectilePosition;
	float gravity;

	// 自由落下用（Y方向）
	DirectX::SimpleMath::Vector3 freeVelocity;
	DirectX::SimpleMath::Vector3 freePosition;

	// 鉛直投げ上げ用（Y方向）
	DirectX::SimpleMath::Vector3 verticalVelocity;
	DirectX::SimpleMath::Vector3 verticalPosition;

	// 斜方投射用（X-Y平面）
	DirectX::SimpleMath::Vector3 obliquVelocity;
	DirectX::SimpleMath::Vector3 obliquPosition;

};

#endif // __SCENE_MOVEOBJECT_H___