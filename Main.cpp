#include "Main.h"
#include "Defines.h"
#include <memory>
#include <wrl/client.h>
#include "DirectX.h"
#include "Geometory.h"
#include "Sprite.h"
#include "Input.h"
#include "SceneRoot.h"
#include "StealthCore.h"
#include "GameUI.h"
#include "imgui/imgui.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_dx11.h"

static float g_dreadFactor = 0.8f;    // 暗さ・ビネット等(ポストプロセス)
static float g_heartbeatBPM = 130.0f;
using Microsoft::WRL::ComPtr;

struct DreadCB
{
	float dreadFactor;    // 恐怖度 (0.0: 通常, 1.0: 絶望)
	float time;           // 時間
	float heartbeatBPM;   // 心拍数
	float pad0;
};

//--- グローバル変数
std::shared_ptr<SceneRoot> g_pScene;
std::shared_ptr<RenderTarget> g_pBackBufferRTV; // 画面出力用
// Main.cpp の上部に追加
std::shared_ptr<VertexShader> g_pDreadVS;
std::shared_ptr<PixelShader> g_pDreadPS;
ComPtr<ID3D11Buffer> g_pDreadCB;
static float g_gameTime = 0.0f;

HRESULT Init(HWND hWnd, UINT width, UINT height)
{
	HRESULT hr;
	hr = InitDirectX(hWnd, width, height, false);
	if (FAILED(hr)) { return hr; }
	Geometory::Init();
	Sprite::Init();
	InitInput();

	// 恐怖ポストプロセス用定数バッファの生成
	D3D11_BUFFER_DESC cbd = {};
	cbd.Usage = D3D11_USAGE_DEFAULT;
	cbd.ByteWidth = sizeof(DreadCB);
	cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	hr = GetDevice()->CreateBuffer(&cbd, nullptr, g_pDreadCB.GetAddressOf());
	if (FAILED(hr)) { return hr; }

	// シーン作成
	g_pScene = std::make_shared<SceneRoot>();
	g_pScene->Init();
	SetWindowText(hWnd, (APP_TITLE + g_pScene->GetSceneName()).c_str());

	// 1. シーン描画用のオフスクリーンレンダーターゲット (RTV)
	auto rtv = g_pScene->CreateObj<RenderTarget>("RTV");
	rtv->Create(DXGI_FORMAT_R8G8B8A8_UNORM, width, height);

	// 2. 最終画面出力用のレンダーターゲット
	g_pBackBufferRTV = std::make_shared<RenderTarget>();
	g_pBackBufferRTV->CreateFromScreen();

	auto dsv = g_pScene->CreateObj<DepthStencil>("DSV");
	hr = dsv->Create(width, height, false);

	// CreateObjが生ポインタ/shared_ptrどちらを返しても対応可能なように取得
	RenderTarget* pRtv = (rtv != nullptr) ? &(*rtv) : nullptr;
	DepthStencil* pDsv = (dsv != nullptr) ? &(*dsv) : nullptr;
	SetRenderTargets(1, &pRtv, pDsv);


	g_pDreadVS = std::make_shared<VertexShader>();
	g_pDreadVS->Load("Assets/Shader/DreadPostProcess_VS.cso");

	g_pDreadPS = std::make_shared<PixelShader>();
	g_pDreadPS->Load("Assets/Shader/DreadPostProcess_PS.cso");

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::StyleColorsDark();
	GameUI::LoadFonts();   // 日本語フォント(タイトル・物語の表示用)。バックエンド初期化の前に呼ぶ
	ImGui_ImplWin32_Init(hWnd);
	ImGui_ImplDX11_Init(GetDevice(), GetContext());

	return hr;
}

void Uninit()
{
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	g_pDreadCB.Reset();
	g_pBackBufferRTV.reset();
	g_pScene->Uninit();
	g_pScene.reset();
	UninitInput();
	Sprite::Uninit();
	Geometory::Uninit();
	UninitDirectX();
}

void Update(HWND hWnd, float tick)
{
	UpdateInput();
	g_pScene->_update(tick);

	if (g_pScene->isSceneChange()) {
		SetWindowText(hWnd, (APP_TITLE + g_pScene->GetSceneName()).c_str());
	}
}

void Draw()
{
	auto context = GetContext();

	RenderTarget* rtv = g_pScene->GetObj<RenderTarget>("RTV");
	DepthStencil* dsv = g_pScene->GetObj<DepthStencil>("DSV");

	// --- 1. オフスクリーンバッファ(RTV)へのシーン描画 ---
	SetRenderTargets(1, &rtv, dsv);

	float color[4] = { 0.05f, 0.05f, 0.08f, 1.0f };
	context->ClearRenderTargetView(rtv->GetView(), color);
	context->ClearDepthStencilView(dsv->GetView(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

	g_pScene->_draw();

	// --- 2. 画面(バックバッファ)へのポストプロセス適用描画 ---
	RenderTarget* pBackRtv = g_pBackBufferRTV.get();
	SetRenderTargets(1, &pBackRtv, nullptr);

	// ★画面バッファをクリア
	float clearBlack[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	context->ClearRenderTargetView(pBackRtv->GetView(), clearBlack);

	g_gameTime += 0.016f;
	DreadCB cbData;
	cbData.time = g_gameTime;
	cbData.dreadFactor = g_dreadFactor;      // 0.8f → 変数
	cbData.heartbeatBPM = g_heartbeatBPM;    // 130.0f → 変数
	cbData.pad0 = 0.0f;
	cbData.dreadFactor = g_dreadFactor * (0.35f + 0.65f * ThreatLevel());
	cbData.heartbeatBPM = 60.0f + (g_heartbeatBPM - 60.0f) * ThreatLevel();
	if (Game().state == GameState::GameClear) { cbData.dreadFactor = 0.0f; cbData.heartbeatBPM = 60.0f; }   // エンディング: 地上の光(暗く重い効果を消す)
	context->UpdateSubresource(g_pDreadCB.Get(), 0, nullptr, &cbData, 0, 0);

	// ★パイプラインの状態をポストプロセス用に正しく上書きリセットする
	g_pDreadVS->Bind();                     // ポスプロ用 VS
	context->GSSetShader(nullptr, nullptr, 0); // 前のパスで残った GS を完全に解除！
	g_pDreadPS->Bind();                     // ポスプロ用 PS

	ID3D11ShaderResourceView* sceneSRV = rtv->GetResource();
	context->PSSetShaderResources(0, 1, &sceneSRV);
	context->PSSetConstantBuffers(0, 1, g_pDreadCB.GetAddressOf());

	// 入力レイアウト解除＆トポロジ設定
	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// フルスクリーン描画
	context->Draw(3, 0);
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	ImGui::Begin("Post Process");
	ImGui::SliderFloat("Dread", &g_dreadFactor, 0.0f, 1.0f);
	ImGui::SliderFloat("Heartbeat BPM", &g_heartbeatBPM, 40.0f, 200.0f);
	ImGui::End();

	g_pScene->_drawImGui();

	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	SwapDirectX();
}