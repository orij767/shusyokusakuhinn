#include "SceneFur.h"
#include "Model.h"
#include "CameraBase.h"
#include "Input.h"

namespace
{
	// ジオメトリシェーダーの定数バッファ(GS_FurShell / GS_FurFin の cbuffer WVP と同じ並び)
	struct FurConstants
	{
		DirectX::XMFLOAT4X4 world;
		DirectX::XMFLOAT4X4 view;
		DirectX::XMFLOAT4X4 proj;
		DirectX::XMFLOAT4 furParam;	// x:モード(0=単独 1=シェル+フィン併用) y:毛の長さ z:垂れ下がり量 w:マスクUV倍率
	};

	// 毛の見た目を決める値(モデルの大きさに合わせて調整する)
	//   spot.fbx は高さ・長さがおよそ 1.7 なので、毛の長さは全長の 2% 弱にしている
	const float FUR_LENGTH = 0.03f;		// 毛の長さ
	const float FUR_DROOP = 0.008f;		// 毛先の垂れ下がり量
	const float MASK_SCALE = 30.0f;		// マスクの繰り返し数(大きいほど毛が細かく密になる)
	const float MODEL_SPACE = 1.5f;		// 3体の牛の間隔
}

void SceneFur::Init()
{
	// シェーダーの読み込み処理
	Shader* shader[] = {
		CreateObj<VertexShader>("VS_Fur"),
		CreateObj<PixelShader>("PS_Fur"),
		CreateObj<GeometryShader>("GS_FurShell"),
		CreateObj<GeometryShader>("GS_FurFin"),
		CreateObj<GeometryShader>("GS_Fur"),
	};
	const char* file[] = {
		"Assets/Shader/VS_Fur.cso",
		"Assets/Shader/PS_Fur.cso",
		"Assets/Shader/GS_FurShell.cso",
		"Assets/Shader/GS_FurFin.cso",
		"Assets/Shader/GS_Fur.cso"
	};
	int shaderNum = _countof(shader);
	for (int i = 0; i < shaderNum; ++i)
	{
		if (FAILED(shader[i]->Load(file[i])))
		{
			MessageBox(NULL, file[i], "Shader Error", MB_OK);
		}
	}

	Texture* pTex;
	pTex = CreateObj<Texture>("ShellMask");
	pTex->Create("Assets/Texture/ShellMask.png");
	pTex = CreateObj<Texture>("FinMask");
	pTex->Create("Assets/Texture/FinMask.png");
}
void SceneFur::Uninit()
{
}
void SceneFur::Update(float tick)
{
}
void SceneFur::Draw()
{
	// 事前情報の取得
	Model* pModel = GetObj<Model>("Model");
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	Texture* pShellMask = GetObj<Texture>("ShellMask");
	Texture* pFinMask = GetObj<Texture>("FinMask");

	// シェーダーの取得
	Shader* pVS = GetObj<Shader>("VS_Fur");
	Shader* pPS = GetObj<Shader>("PS_Fur");
	Shader* pGSShell = GetObj<Shader>("GS_FurShell");
	Shader* pGSFin = GetObj<Shader>("GS_FurFin");
	Shader* pGSFur = GetObj<Shader>("GS_Fur");
	if (!pModel || !pCamera || !pShellMask || !pFinMask || !pVS || !pPS || !pGSShell || !pGSFin || !pGSFur) return;

	// 定数バッファに渡すカメラの情報(PS: 視線ベクトルの計算用)
	DirectX::XMFLOAT3 camPos = pCamera->GetPos();
	DirectX::XMFLOAT4 camera[] = {
		{camPos.x, camPos.y, camPos.z, 0.0f}
	};

	// 定数バッファに渡す行列などの情報(GS)
	FurConstants cb = {};
	cb.view = pCamera->GetView();
	cb.proj = pCamera->GetProj();

	// 1回ぶんの描画。mode: 0=単独 1=併用 / pGS: 使うジオメトリシェーダー / x: 表示位置
	auto drawFur = [&](Shader* pGS, float mode, float x, Texture* pMask1, Texture* pMask2)
	{
		DirectX::XMStoreFloat4x4(&cb.world,
			DirectX::XMMatrixTranspose(DirectX::XMMatrixTranslation(x, 0.0f, 0.0f)));
		cb.furParam = DirectX::XMFLOAT4(mode, FUR_LENGTH, FUR_DROOP, MASK_SCALE);

		pPS->SetTexture(1, pMask1);
		pPS->SetTexture(2, pMask2);
		pPS->WriteBuffer(0, camera);
		pGS->WriteBuffer(0, &cb);

		pModel->SetVertexShader(pVS);
		pModel->SetPixelShader(pPS);
		pGS->Bind();
		pModel->Draw();
		GeometryShader::Unbind();
	};

	//--- シェル法の描画(左)
	drawFur(pGSShell, 0.0f, 0.0f, pShellMask, pShellMask);

	//--- フィン法の描画(中央)
	drawFur(pGSFin, 0.0f, MODEL_SPACE, pFinMask, pFinMask);

	//--- シェル・フィンを組み合わせた表示(右)
	//   GS_Fur 1つでシェルとフィンを同時に出す。
	//   シェルで毛の厚みを出し、真横から見たときに薄くなる部分をフィンで補う
	drawFur(pGSFur, 1.0f, MODEL_SPACE * 2.0f, pShellMask, pFinMask);
}
