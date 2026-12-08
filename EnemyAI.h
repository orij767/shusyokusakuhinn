#pragma once

#include <vector>
#include <directxmath.h>

using namespace DirectX;

// Vector3 構造体
struct Vec3
{
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	Vec3() = default;
	Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
	Vec3(const XMFLOAT3& v) : x(v.x), y(v.y), z(v.z) {}

	XMFLOAT3 ToXMFLOAT3() const { return XMFLOAT3(x, y, z); }

	float Length() const { return sqrtf(x * x + y * y + z * z); }

	Vec3 Normalized() const
	{
		float len = Length();
		if (len < 0.0001f) return Vec3(0, 0, 0);
		return Vec3(x / len, y / len, z / len);
	}

	static float Distance(const Vec3& a, const Vec3& b)
	{
		float dx = a.x - b.x;
		float dy = a.y - b.y;
		float dz = a.z - b.z;
		return sqrtf(dx * dx + dy * dy + dz * dz);
	}
};

// プレイヤー認識用入力データ
struct PerceptionInput
{
	Vec3 playerPosition;
	Vec3 playerForward;
	bool isFlashlightOn = false;
	bool isCrouching = false;
	bool isRunning = false;
	float playerNoiseLevel = 0.0f;
};

// エネミーのAIステート
enum class EnemyState
{
	Patrol,
	Suspicious,
	Search,
	Chase,
	Attack
};

class EnemyAI
{
public:
	EnemyAI();
	~EnemyAI() = default;

	void Initialize(const Vec3& startPosition, const std::vector<Vec3>& patrolPoints);
	void Update(float deltaTime, const PerceptionInput& perception);

	// ゲッター
	Vec3 GetPosition() const { return m_position; }
	Vec3 GetForward() const { return m_forward; }
	EnemyState GetState() const { return m_state; }
	float GetPlayerDreadFactor(const Vec3& playerPos) const;

private:
	bool CanSeePlayer(const PerceptionInput& perception) const;
	bool CanHearPlayer(const PerceptionInput& perception) const;

	void UpdatePatrol(float deltaTime);
	void UpdateSuspicious(float deltaTime, const PerceptionInput& perception);
	void UpdateSearch(float deltaTime);
	void UpdateChase(float deltaTime, const PerceptionInput& perception);
	void UpdateAttack(float deltaTime);

	void MoveTowards(const Vec3& target, float speed, float deltaTime);

private:
	Vec3 m_position = { 0.0f, 0.0f, 0.0f };
	Vec3 m_forward = { 0.0f, 0.0f, 1.0f };
	Vec3 m_lastKnownPlayerPos = { 0.0f, 0.0f, 0.0f };

	EnemyState m_state = EnemyState::Patrol;

	std::vector<Vec3> m_patrolRoute;
	size_t m_currentPatrolIndex = 0;

	float m_stateTimer = 0.0f;
	float m_suspicionLevel = 0.0f; // 0.0 ~ 1.0

	// パラメータ
	float m_walkSpeed = 2.0f;
	float m_runSpeed = 4.5f;
	float m_sightDistance = 15.0f;
	float m_sightAngleCos = 0.5f; // 約60度
	float m_hearDistance = 10.0f;
};