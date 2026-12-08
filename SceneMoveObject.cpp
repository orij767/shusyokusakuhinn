#include "math.h"
#include "SceneBlank.h"
#include "Geometory.h"
#include "DebugLog.h"
#include "SceneMoveObject.h"

using namespace DirectX;
using namespace DirectX::SimpleMath;

void SceneMoveObject::Init()
{
	//等速運動の初期化（X方向）
	uniformVelocity = Vector3(3.0f, 0.0f, 0.0f);
	uniformPosition = Vector3(-8.0f, 0.0f, 0.0f);

	// 等加速度運動の初期化（Y方向）
	acceleratedVelocity = Vector3(0.0f, 0.0f, 0.0f);
	acceleratedPosition = Vector3(-8.0f, 1.0f, 0.0f);
	acceleration = Vector3(2.0f, 0.0f, 0.0f);

	// 水平投射の初期化（Z方向）
	projectileVelocity = Vector3(0.0f, 0.0f, 4.0f);
	projectilePosition = Vector3(0.0f, 5.0f, -8.0f);
	gravity = 19.8f;

	// 自由落下の初期化（Y方向）
	freeVelocity = Vector3(0.0f, 0.0f, 0.0f);
	freePosition = Vector3(4.0f, 5.0f, 0.0f);

	// 鉛直投げ上げの初期化（Y方向）
	verticalVelocity = Vector3(0.0f, 6.0f, 0.0f);
	verticalPosition = Vector3(8.0f, 0.0f, 0.0f);

	// 斜方投射の初期化（X-Y平面）
	float angle = DirectX::XM_PI / 4.0f;  // 45度
	float initialSpeed = 8.0f;
	obliquVelocity = Vector3(initialSpeed * cosf(angle), initialSpeed * sinf(angle), 0.0f);
	obliquPosition = Vector3(-8.0f, 0.0f, 8.0f);
}
void SceneMoveObject::Uninit()
{

}
void SceneMoveObject::Update(float tick)
{
	// 等速運動（X方向）
	uniformPosition.x += uniformVelocity.x * tick;
	if (uniformPosition.x > 10.0f)
	{
		uniformPosition.x = -10.0f;
	}

	// 等加速度運動（X方向）
	acceleratedVelocity.x += acceleration.x * tick;
	acceleratedPosition.x += acceleratedVelocity.x * tick;
	if (acceleratedPosition.x > 10.0f)
	{
		acceleratedPosition.x = -10.0f;
		acceleratedVelocity.x = 0.0f;
	}

	// 水平投射（Z方向）
	projectilePosition.z += projectileVelocity.z * tick;
	projectilePosition.y -= 0.5f * gravity * tick * tick;
	if (projectilePosition.y <= 0.0f)
	{
		projectilePosition = Vector3(0.0f, 5.0f, -8.0f);
	}
	if (projectilePosition.z > 8.0f)
	{
		projectilePosition.z = -8.0f;
	}

	// 自由落下（Y方向）
	freeVelocity.y -= gravity * tick;
	freePosition.y += freeVelocity.y * tick;
	if (freePosition.y <= 0.0f)
	{
		freePosition = Vector3(4.0f, 5.0f, 0.0f);
		freeVelocity.y = 0.0f;
	}

	// 鉛直投げ上げ（Y方向）
	verticalVelocity.y -= gravity * tick;
	verticalPosition.y += verticalVelocity.y * tick;
	if (verticalPosition.y <= 0.0f)
	{
		verticalPosition.y = 0.0f;
		verticalVelocity.y = 6.0f;
	}

	// 斜方投射（X-Y平面）
	obliquVelocity.y -= gravity * tick;
	obliquPosition.x += obliquVelocity.x * tick;
	obliquPosition.y += obliquVelocity.y * tick;
	obliquPosition.z += obliquVelocity.z * tick;
	if (obliquPosition.y <= 0.0f)
	{
		float angle = DirectX::XM_PI / 4.0f;
		float initialSpeed = 8.0f;
		obliquVelocity = Vector3(initialSpeed * cosf(angle), initialSpeed * sinf(angle), 0.0f);
		obliquPosition = Vector3(-8.0f, 0.0f, 8.0f);
	}
}
void SceneMoveObject::Draw()
{
	// 等速運動の描画(赤、X軸に沿って移動)
	{
		DirectX::XMFLOAT4X4 mat;
		DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixTranspose(
			DirectX::XMMatrixScaling(0.5f, 0.5f, 0.5f) *
			DirectX::XMMatrixTranslation(uniformPosition.x, uniformPosition.y, uniformPosition.z)));

		Geometory::SetWorld(mat);
		Geometory::SetColor(DirectX::XMFLOAT4(1.0f, 0.0f, 0.0f, 1.0f));
		Geometory::DrawSphere();
		
	}

	// 等加速度運動の描画(緑、X軸に沿って移動)
	{
		DirectX::XMFLOAT4X4 mat;
		DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixTranspose(
			DirectX::XMMatrixScaling(0.5f, 0.5f, 0.5f) *
			DirectX::XMMatrixTranslation(acceleratedPosition.x, acceleratedPosition.y, acceleratedPosition.z)));

		Geometory::SetWorld(mat);
		Geometory::SetColor(DirectX::XMFLOAT4(0.0f, 1.0f, 0.0f, 1.0f));
		Geometory::DrawSphere();
	
	}

	// 水平投射の描画(青、Z軸に沿って移動しつつY方向に落下)
	{
		DirectX::XMFLOAT4X4 mat;
		DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixTranspose(
			DirectX::XMMatrixScaling(0.5f, 0.5f, 0.5f) *
			DirectX::XMMatrixTranslation(projectilePosition.x, projectilePosition.y, projectilePosition.z)));

		Geometory::SetWorld(mat);
		Geometory::SetColor(DirectX::XMFLOAT4(0.0f, 0.0f, 1.0f, 1.0f));
		Geometory::DrawSphere();
		
	}
	// 自由落下の描画(黄、Y軸に沿って落下)
	{
		DirectX::XMFLOAT4X4 mat;
		DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixTranspose(
			DirectX::XMMatrixScaling(0.5f, 0.5f, 0.5f) *
			DirectX::XMMatrixTranslation(freePosition.x, freePosition.y, freePosition.z)));
		Geometory::SetWorld(mat);
		Geometory::SetColor(DirectX::XMFLOAT4(1.0f, 1.0f, 0.0f, 1.0f));
		Geometory::DrawSphere();
		
	}

	// 鉛直投げ上げの描画(マゼンタ、Y軸に沿って上下運動)
	{
		DirectX::XMFLOAT4X4 mat;
		DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixTranspose(
			DirectX::XMMatrixScaling(0.5f, 0.5f, 0.5f) *
			DirectX::XMMatrixTranslation(verticalPosition.x, verticalPosition.y, verticalPosition.z)));
		Geometory::SetWorld(mat);
		Geometory::SetColor(DirectX::XMFLOAT4(1.0f, 0.0f, 1.0f, 1.0f));
		Geometory::DrawSphere();
		
	}

	// 斜方投射の描画(シアン、X-Z平面で45度投射)
	{
		DirectX::XMFLOAT4X4 mat;
		DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixTranspose(
			DirectX::XMMatrixScaling(0.5f, 0.5f, 0.5f) *
			DirectX::XMMatrixTranslation(obliquPosition.x, obliquPosition.y, obliquPosition.z)));
		Geometory::SetWorld(mat);
		Geometory::SetColor(DirectX::XMFLOAT4(0.0f, 1.0f, 1.0f, 1.0f));
		Geometory::DrawSphere();
		
	}


}
