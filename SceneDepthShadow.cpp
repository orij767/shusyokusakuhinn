#include "SceneDepthShadow.h"
#include "Model.h"
#include "CameraBase.h"
#include "LightBase.h"
#include "Input.h"
#include "Sprite.h"
#include "Defines.h"

void SceneDepthShadow::Init()
{
	// シェーダー読み込み
	Shader* shader[] = {
		CreateObj<VertexShader>("VS_Object"),
		CreateObj<PixelShader>("PS_TexColor"),
		CreateObj<PixelShader>("PS_WriteDepth"),
		CreateObj<VertexShader>("VS_SpriteShadow"),
		CreateObj<PixelShader>("PS_Shadow")
	};
	const char* filePath[] = {
		"Assets/Shader/VS_Object.cso",
		"Assets/Shader/PS_TexColor.cso",
		"Assets/Shader/PS_WriteDepth.cso",
		"Assets/Shader/VS_SpriteShadow.cso",
		"Assets/Shader/PS_Shadow.cso"
	};
	static_assert(_countof(shader) == _countof(filePath), "");
	for (int i = 0; i < _countof(shader); ++i)
		shader[i]->Load(filePath[i]);

	// パラメータ設定
	m_index = 0;
	m_isMulti = false;

	// レンダーターゲット作成
	RenderTarget* pRTV = CreateObj<RenderTarget>("DepthWriteRTV");
	// 奥行の情報を細かく保存するために、R8G8B8A8の
	// 各8bitではなくR32のデカい区切りで書き込みする
	pRTV->Create(DXGI_FORMAT_R32_FLOAT, SCREEN_WIDTH, SCREEN_HEIGHT);
	// 深度バッファ
	DepthStencil* pDSV = CreateObj<DepthStencil>("DepthWriteDSV");
	pDSV->Create(SCREEN_WIDTH, SCREEN_HEIGHT, false);

	Sprite::SetVertexShader(nullptr);
	Sprite::SetPixelShader(nullptr);
}
void SceneDepthShadow::Uninit()
{
}
void SceneDepthShadow::Update(float tick)
{
}
void SceneDepthShadow::Draw()
{
	
}