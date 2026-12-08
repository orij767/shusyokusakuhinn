#ifndef __SCENE_DEPTH_SHADOW_H__
#define __SCENE_SHADOW_H__

#include "SceneBase.hpp"

class SceneDepthShadow : public SceneBase
{
public:
	void Init();
	void Uninit();
	void Update(float tick);
	void Draw();

private:
	bool m_isMulti;
	int m_index;
};

#endif // __SCENE_DEPTH_SHADOW_H__