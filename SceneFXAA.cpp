#include "SceneFXAA.h"
#include "Model.h"
#include "CameraBase.h"
#include "LightBase.h"
#include "Input.h"
#include "Sprite.h"
#include "Defines.h"

void SceneFXAA::Init()
{
	m_time = 0.0f;

	// シェーダーの読み込み処理
	Shader* shader[] = {
		CreateObj<VertexShader>("VS_Object"),
		CreateObj<PixelShader>("PS_TexColor"),
	};
	const char* file[] = {
		"Assets/Shader/VS_Object.cso",
		"Assets/Shader/PS_TexColor.cso",
	};
	int shaderNum = _countof(shader);
	for (int i = 0; i < shaderNum; ++i)
	{
		if (FAILED(shader[i]->Load(file[i])))
		{
			MessageBox(NULL, file[i], "Shader Error", MB_OK);
		}
	}

}
void SceneFXAA::Uninit()
{
}
void SceneFXAA::Update(float tick)
{
	m_time += tick;

}
void SceneFXAA::Draw()
{
	// 事前情報の取得
	Model* pModel = GetObj<Model>("Model");
	Model* pField = GetObj<Model>("FieldModel");
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	LightBase* pLight = GetObj<LightBase>("Light");
	RenderTarget* pRTV = GetObj<RenderTarget>("RTV");
	DepthStencil* pDSV = GetObj<DepthStencil>("DSV");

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

	// シェーダーの取得
	Shader* shader[] = {
		GetObj<Shader>("VS_Object"),
		GetObj<Shader>("PS_TexColor"),
	};
	int shaderPair[][2] = {
		{0, 1}, // 通常表示
	};


	// 描画を元に戻す
	SetRenderTargets(1, &pRTV, pDSV);

	// 座標の更新
	DirectX::XMStoreFloat4x4(&mat[0],
		DirectX::XMMatrixTranspose(
			DirectX::XMMatrixTranslation(
			0.0f, 0.0f, 0.0f
			)));

	mat[0] = mat[0] * pModel->GetScaleBaseMatrix();
	// 定数バッファの更新
	shader[shaderPair[0][0]]->WriteBuffer(0, mat);
	shader[shaderPair[0][0]]->WriteBuffer(1, light);
	shader[shaderPair[0][1]]->WriteBuffer(0, light);
	shader[shaderPair[0][1]]->WriteBuffer(1, camera);

	pModel->SetVertexShader(shader[shaderPair[0][0]]);
	pModel->SetPixelShader(shader[shaderPair[0][1]]);
	pModel->Draw();

	pField->SetVertexShader(shader[shaderPair[0][0]]);
	pField->SetPixelShader(shader[shaderPair[0][1]]);
	pField->Draw();
}
