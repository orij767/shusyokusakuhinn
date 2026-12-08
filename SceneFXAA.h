#ifndef __SCENE_FXAA_H__
#define __SCENE_FXAA_H__

#include "SceneBase.hpp"

class SceneFXAA : public SceneBase
{
public:
	void Init();
	void Uninit();
	void Update(float tick);
	void Draw();
private:
	float m_time; // 経過時間
	bool m_isFXAA;
};

#endif // __SCENE_FXAA_H__
