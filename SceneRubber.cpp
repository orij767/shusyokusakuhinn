#include "SceneRubber.h"
#include "Geometory.h"
#include "Input.h"

#include "DebugLog.h"

void SceneRubber::Init()
{
	for (int i = 0; i < SPRING_MAX; i++)
	{
		SPRING spring;

		if (i == 0) {
			spring.onLock = true;
		}
		else {
			spring.onLock = false;
		}
		spring.position = DirectX::XMFLOAT3(5.0f, 10.0f - i * DEFAULT_LENGTH, 5.0f);
		spring.velocity = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f);
		springList[i] = spring;
	}
}
void SceneRubber::Uninit()
{

}
void SceneRubber::Update(float tick)
{
	m_time += tick;
	bool isInput = false;

	// 球(バネ)の移動
	if (IsKeyPress(VK_UP)){
		springList[selectIndex].position.z += 0.3f;
		isInput = true;
	}
	if (IsKeyPress(VK_LEFT)) {
		springList[selectIndex].position.x += -0.3f;
		isInput = true;
	}
	if (IsKeyPress(VK_DOWN)) {
		springList[selectIndex].position.z += -0.3f;
		isInput = true;
	}
	if (IsKeyPress(VK_RIGHT)) {
		springList[selectIndex].position.x += 0.3f;
		isInput = true;
	}
	if (IsKeyPress(VK_SPACE)) {
		springList[selectIndex].position.y += -0.3f;
		isInput = true;
	}
	if (IsKeyPress(VK_CONTROL)) {
		springList[selectIndex].position.y += 0.3f;
		isInput = true;
	}

	// 操作する球(バネ)を変更
	if (IsKeyTrigger('Z')) {
		selectIndex++;
		if (selectIndex >= SPRING_MAX) selectIndex = 0;
	}
	if (IsKeyTrigger('X')) {
		selectIndex--;
		if (selectIndex < 0) selectIndex = SPRING_MAX - 1;
	}

	// ばね更新処理-------------------------------------------------------------------------------------
	for (int i = 0; i < SPRING_MAX; i++)
	{
		DirectX::XMFLOAT3 resistance;

		// 上方向のテンション計算処理


		// 下方向のテンション計算処理


		// 抵抗力を計算する


		// 合力を計算する(合力＝重力＋張力↑＋張力↓＋抵抗力)


		// 合力と質量から加速度を求める


		// 速度に加速度を加える


		// 速度から座標を移動

	}
}
void SceneRubber::Draw()
{
	DirectX::XMFLOAT4 color = DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);

	for (int i = 0; i < SPRING_MAX; i++)
	{
		if (i != 0) {
			Geometory::AddLine(springList[i].position, color, springList[i - 1].position, color);
			Geometory::DrawLines();
		}

		// 球の座標行列作成
		DirectX::XMFLOAT4X4 mat;
		DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixTranspose(
			DirectX::XMMatrixTranslation(springList[i].position.x, springList[i].position.y, springList[i].position.z)	// 球の座標
		));

		Geometory::SetWorld(mat);		// 行列セット

		// 選択中の球(バネ)は色を変える
		if(i == selectIndex) Geometory::SetColor(DirectX::XMFLOAT4(1.0f, 0.0f, 0.0f, 1.0f));
		else Geometory::SetColor(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f));

		Geometory::DrawSphere();		// 球描画
	}
}
