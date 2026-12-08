#include "EnemyAI.h"
#include <algorithm>
#include <cmath>

EnemyAI::EnemyAI()
{}

void EnemyAI::Initialize(const Vec3& startPosition, const std::vector<Vec3>& patrolPoints)
{
	m_position = startPosition;
	m_patrolRoute = patrolPoints;
	m_currentPatrolIndex = 0;
	m_state = EnemyState::Patrol;
	m_stateTimer = 0.0f;
	m_suspicionLevel = 0.0f;
}

bool EnemyAI::CanSeePlayer(const PerceptionInput& perception) const
{
	Vec3 toPlayer = Vec3(perception.playerPosition.x - m_position.x,
		perception.playerPosition.y - m_position.y,
		perception.playerPosition.z - m_position.z);

	float dist = toPlayer.Length();
	if (dist > m_sightDistance) return false;

	Vec3 dirToPlayer = toPlayer.Normalized();
	float dot = m_forward.x * dirToPlayer.x + m_forward.y * dirToPlayer.y + m_forward.z * dirToPlayer.z;

	// 視界角内かチェック
	if (dot < m_sightAngleCos) return false;

	// 懐中電灯がついている場合は見つかりやすくなる
	if (perception.isFlashlightOn && dist < m_sightDistance * 1.5f)
	{
		return true;
	}

	return true;
}

bool EnemyAI::CanHearPlayer(const PerceptionInput& perception) const
{
	float dist = Vec3::Distance(m_position, perception.playerPosition);
	float effectiveHearDist = m_hearDistance * perception.playerNoiseLevel;

	return dist <= effectiveHearDist;
}

void EnemyAI::Update(float deltaTime, const PerceptionInput& perception)
{
	m_stateTimer += deltaTime;

	bool canSee = CanSeePlayer(perception);
	bool canHear = CanHearPlayer(perception);

	if (canSee || canHear)
	{
		m_lastKnownPlayerPos = perception.playerPosition;
	}

	switch (m_state)
	{
	case EnemyState::Patrol:
		if (canSee)
		{
			m_state = EnemyState::Chase;
			m_stateTimer = 0.0f;
		}
		else if (canHear)
		{
			m_state = EnemyState::Suspicious;
			m_stateTimer = 0.0f;
		}
		else
		{
			UpdatePatrol(deltaTime);
		}
		break;

	case EnemyState::Suspicious:
		UpdateSuspicious(deltaTime, perception);
		break;

	case EnemyState::Search:
		UpdateSearch(deltaTime);
		break;

	case EnemyState::Chase:
		UpdateChase(deltaTime, perception);
		break;

	case EnemyState::Attack:
		UpdateAttack(deltaTime);
		break;
	}
}

void EnemyAI::UpdatePatrol(float deltaTime)
{
	if (m_patrolRoute.empty()) return;

	Vec3 target = m_patrolRoute[m_currentPatrolIndex];
	MoveTowards(target, m_walkSpeed, deltaTime);

	if (Vec3::Distance(m_position, target) < 0.5f)
	{
		m_currentPatrolIndex = (m_currentPatrolIndex + 1) % m_patrolRoute.size();
	}
}

void EnemyAI::UpdateSuspicious(float deltaTime, const PerceptionInput& perception)
{
	MoveTowards(m_lastKnownPlayerPos, m_walkSpeed, deltaTime);

	if (CanSeePlayer(perception))
	{
		m_state = EnemyState::Chase;
		m_stateTimer = 0.0f;
	}
	else if (m_stateTimer > 4.0f)
	{
		m_state = EnemyState::Search;
		m_stateTimer = 0.0f;
	}
}

void EnemyAI::UpdateSearch(float deltaTime)
{
	// 周囲を見回す（タイマー経過後にパトロール復帰）
	if (m_stateTimer > 5.0f)
	{
		m_state = EnemyState::Patrol;
		m_stateTimer = 0.0f;
	}
}

void EnemyAI::UpdateChase(float deltaTime, const PerceptionInput& perception)
{
	MoveTowards(perception.playerPosition, m_runSpeed, deltaTime);

	float dist = Vec3::Distance(m_position, perception.playerPosition);
	if (dist < 1.5f)
	{
		m_state = EnemyState::Attack;
		m_stateTimer = 0.0f;
	}
	else if (!CanSeePlayer(perception) && m_stateTimer > 5.0f)
	{
		m_state = EnemyState::Search;
		m_stateTimer = 0.0f;
	}
}

void EnemyAI::UpdateAttack(float deltaTime)
{
	if (m_stateTimer > 1.5f)
	{
		m_state = EnemyState::Chase;
		m_stateTimer = 0.0f;
	}
}

void EnemyAI::MoveTowards(const Vec3& target, float speed, float deltaTime)
{
	Vec3 dir = Vec3(target.x - m_position.x, target.y - m_position.y, target.z - m_position.z);
	float dist = dir.Length();

	if (dist > 0.001f)
	{
		Vec3 normDir = dir.Normalized();
		m_position.x += normDir.x * speed * deltaTime;
		m_position.y += normDir.y * speed * deltaTime;
		m_position.z += normDir.z * speed * deltaTime;

		m_forward = normDir;
	}
}

float EnemyAI::GetPlayerDreadFactor(const Vec3& playerPos) const
{
	float dist = Vec3::Distance(m_position, playerPos);
	const float maxDreadDist = 12.0f;

	if (dist >= maxDreadDist) return 0.0f;

	float factor = 1.0f - (dist / maxDreadDist);
	if (m_state == EnemyState::Chase)
	{
		factor *= 1.5f;
	}

	return std::clamp(factor, 0.0f, 1.0f);
}