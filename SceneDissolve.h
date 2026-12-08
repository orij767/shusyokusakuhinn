#ifndef __SCENE_DISSOLVE_H__
#define __SCENE_DISSOLVE_H__

#include "SceneBase.hpp"

class SceneDissolve : public SceneBase
{
public:
	void Init();
	void Uninit();
	void Update(float tick);
	void Draw();
private:
	float m_time; // Œo‰ßŽžŠÔ
};

#endif // __SCENE_DISSOLVE_H__