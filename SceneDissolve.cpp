#include "SceneDissolve.h"
#include "Model.h"
#include "CameraBase.h"
#include "LightBase.h"
#include "Input.h"
#include "Sprite.h"

void SceneDissolve::Init()
{
	m_time = 0.0f;

	// シェーダーの読み込み処理
	Shader* shader[] = {
		CreateObj<VertexShader>("VS_Object"),
		CreateObj<PixelShader>("PS_Dissolve"),
	};
	const char* file[] = {
		"Assets/Shader/VS_Object.cso",
		"Assets/Shader/PS_Dissolve.cso",
	};
	int shaderNum = _countof(shader);
	for (int i = 0; i < shaderNum; ++i)
	{
		if (FAILED(shader[i]->Load(file[i])))
		{
			MessageBox(NULL, file[i], "Shader Error", MB_OK);
		}
	}

	// テクスチャの読み込み
	Texture* pTex = CreateObj<Texture>("DissolveTex");
	pTex->Create("Assets/Texture/dissolve.png");
}
void SceneDissolve::Uninit()
{
}
void SceneDissolve::Update(float tick)
{
	m_time += tick;
}
void SceneDissolve::Draw()
{
	// 事前情報の取得
	Model* pModel = GetObj<Model>("Model");
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	LightBase* pLight = GetObj<LightBase>("Light");

	// 定数バッファに渡す行列の情報
	DirectX::XMFLOAT4X4 mat[3];
	DirectX::XMStoreFloat4x4(&mat[0], DirectX::XMMatrixIdentity());
	mat[1] = pCamera->GetView();
	mat[2] = pCamera->GetProj();
	// 定数バッファに渡すライトの情報
	DirectX::XMFLOAT3 lightDir =
		pLight->GetDirection();
	DirectX::XMFLOAT4 light[] = {
		pLight->GetDiffuse(),
		pLight->GetAmbient(),
		{lightDir.x, lightDir.y, lightDir.z, 0.0f}
	};
	// 定数バッファに渡すカメラの情報
	DirectX::XMFLOAT3 camPos = pCamera->GetPos();
	DirectX::XMFLOAT4 camera[] = {
		{camPos.x, camPos.y, camPos.z, 0.0f}
	};
	// ディゾルブの情報
	DirectX::XMFLOAT4 dissolve[] = {
		// 表示非表示の閾値, 変化範囲, 未使用x2
		{fmodf(m_time, 5.0f) / 5.0f, 0.1f, 0.0f, 0.0f}
	};

	// シェーダーの取得
	Shader* shader[] = {
		GetObj<Shader>("VS_Object"),
		GetObj<Shader>("PS_Dissolve"),
	};

	// テクスチャの設定
	Texture* pTex = GetObj<Texture>("DissolveTex");
	shader[1]->SetTexture(1, pTex);

	// 座標の更新
	DirectX::XMStoreFloat4x4(&mat[0],DirectX::XMMatrixTranspose(DirectX::XMMatrixTranslation(0.0f, 0.0f, 0.0f)));

	mat[0] = mat[0] * pModel->GetScaleBaseMatrix();
	// 定数バッファの更新
	shader[0]->WriteBuffer(0, mat);
	shader[0]->WriteBuffer(1, light);
	shader[1]->WriteBuffer(0, light);
	shader[1]->WriteBuffer(1, dissolve);

	pModel->SetVertexShader(shader[0]);
	pModel->SetPixelShader(shader[1]);
	pModel->Draw();
}