#include "Enemy.h"
#include <cmath>
#include <algorithm>

static constexpr float PI = 3.14159265358979323846f;
static constexpr int FRAME_W = 56;
static constexpr int FRAME_H = 56;
static constexpr int FRAME_COUNT = 4;

// Calculates the squared length of a vector without using sqrt.
float Enemy::lengthSqr(const sf::Vector2f& v)
{
	return v.x * v.x + v.y * v.y;
}


// Calculates the dot product used to compare direction angles.
float Enemy::dot(const sf::Vector2f& a, const sf::Vector2f& b)
{
	return a.x * b.x + a.y * b.y;
}

// Rotates a vector by a given angle in radians.
sf::Vector2f Enemy::rotate(const sf::Vector2f& v, float radians)
{
	const float c = std::cos(radians);
	const float s = std::sin(radians);
	return { v.x * c - v.y * s, v.x * s + v.y * c };
}

// Creates a patrolling enemy, sets up its hitbox, sprite, patrol path, and vision cone.
Enemy::Enemy(sf::Vector2f startPos, std::vector<sf::Vector2f> patrolPoints, const sf::Texture& tex)
	: e_patrolPoints(std::move(patrolPoints))
{
	const float size = 32.0f;
	e_body.setSize({ size,size });
	e_body.setFillColor(sf::Color(200, 80, 80));

	e_body.setPosition(startPos);

	//const float size = 28.0f;
	e_body.setSize({ size, size });
	e_body.setPosition(startPos);

	e_sprite.setTexture(tex);
	e_sprite.setTextureRect({ 0, 0, FRAME_W, FRAME_H });
	e_sprite.setScale(0.5f, 0.5f);
	e_sprite.setPosition(e_body.getPosition());

	if (e_patrolPoints.empty())
	{
		e_patrolPoints.push_back(startPos);
	}

	e_visionCone.setPointCount(3);
	e_visionCone.setFillColor(sf::Color(255, 255, 0, 70));
	updateVisionCone();
}

// Creates a turret enemy, sets up its hitbox, sprite, initial facing direction, and vision cone.
Enemy::Enemy(sf::Vector2f startPos, const sf::Texture& tex)
{
	type = EnemyType::Turret;

	const float size = 32.0f;
	e_body.setSize({ size, size });
	e_body.setPosition(startPos);

	e_sprite.setTexture(tex);
	e_sprite.setTextureRect({ 0, 0, FRAME_W, FRAME_H });
	e_sprite.setScale(0.5f, 0.5f);
	e_sprite.setPosition(e_body.getPosition());

	facingDir = { 1.0f,0.0f };

	e_visionCone.setPointCount(3);
	e_visionCone.setFillColor(sf::Color(255, 255, 0, 70));
	updateVisionCone();
}

// Sets the movement speed used by patrolling enemies.
void Enemy::setSpeed(float pixelsPerSecond)
{
	speedPPS = pixelsPerSecond;
}

// Configures this enemy as a turret that continuously spins at the given degrees per second.
void Enemy::setTurretScan(float dPS)
{
	type = EnemyType::Turret;
	turretMode = TurretMode::Spin;
	scanDPS = dPS;
}

// Configures this enemy as a turret that sweeps between angle offsets around a base angle.
void Enemy::setTurretSweep(float baseDeg, float minOffsetDeg, float maxOffsetDeg, float dPS)
{
	type = EnemyType::Turret;
	turretMode = TurretMode::Sweep;

	baseAngleDeg = baseDeg;
	scanMinDeg = minOffsetDeg;
	scanMaxDeg = maxOffsetDeg;
	scanDPS = dPS;
	scanAngleDeg = 0.0f;
	scanDir = 1.0f;
}

// Returns the world position at the centre of the enemy hitbox.
sf::Vector2f Enemy::getCentre() const
{
	return e_body.getPosition() + e_body.getSize() * 0.5f;
}

// Rebuilds the triangular vision cone based on the enemy position, facing direction, range, and angle.
void Enemy::updateVisionCone() 
{
	const sf::Vector2f origin = getCentre();
	// Converts radians to degrees
	const float halfAngleRad = (visionHalfAngleDeg * PI / 180.0f);

	// Rotates facing direction to get the edges of the vision cone
	const sf::Vector2f leftDir = rotate(facingDir, -halfAngleRad);
	const sf::Vector2f rightDir = rotate(facingDir, +halfAngleRad);

	e_visionCone.setPoint(0, origin);
	e_visionCone.setPoint(1, origin + leftDir * visionRange);
	e_visionCone.setPoint(2, origin + rightDir * visionRange);
}

// Checks whether the player is within sight range, inside the cone angle, and not blocked by obstacles.
bool Enemy::playerInVisionCone(sf::Vector2f playerCentre, bool playerSneaking, const std::vector<Obstacle>& obstacles) const
{
	const sf::Vector2f origin = getCentre();
	sf::Vector2f toPlayer = playerCentre - origin; // Vector from enemy to player

	const float distTo = lengthSqr(toPlayer);
	const sf::Vector2f toPlayerN = normalise(toPlayer);
	float d = dot(facingDir, toPlayerN);

	d = std::clamp(d, -1.0f, 1.0f);

	// Sneak-adjusted vision
	const float effectiveRange = playerSneaking ? visionRange * 0.65f : visionRange;
	const float effectiveHalfAngleDeg = playerSneaking ? visionHalfAngleDeg * 0.6f : visionHalfAngleDeg;

	// Distance check
	if (distTo > effectiveRange * effectiveRange)
		return false;

	// Angle check
	const float angle = std::acos(d);
	const float halfAngleRad = (effectiveHalfAngleDeg * PI / 180.0f);

	if (angle > halfAngleRad)
		return false;

	// Check if player is blocked by walls
	return lineOfSight(origin, playerCentre, obstacles);
}

// Tests whether a straight line between two points is blocked by any obstacle.
bool Enemy::lineOfSight(sf::Vector2f from, sf::Vector2f to, const std::vector<Obstacle>& obstacles)
{
	const sf::Vector2f d = to - from;
	const float adx = std::abs(d.x);
	const float ady = std::abs(d.y);
	const float maxDelta = std::max(adx, ady);
	if (maxDelta <= 0.0001f)
		return true;

	const float step = 4.0f;
	const int steps = static_cast<int>(maxDelta / step) + 1;
	const sf::Vector2f inc = d / static_cast<float>(steps);

	sf::Vector2f p = from;
	for (int i = 0; i <= steps; i++)
	{
		for (const auto& o : obstacles)
		{
			if (o.rect().contains(p))
				return false;
		}
		p += inc;
	}

	return true;
}

// Updates enemy AI, movement, vision, alertness, turret scanning/lock-on, and animation for one frame.
void Enemy::update(float dt, sf::Vector2f playerCentre, bool playerSneaking, const std::vector<Obstacle>& obstacles)
{
	previousState = aiState;

	if (type == EnemyType::Turret)
	{
		bool seesPlayerNow = playerInVisionCone(playerCentre, playerSneaking, obstacles);

		if (seesPlayerNow)
		{
			turretLockedOn = true;
		}

		if (turretLockedOn)
		{
			sf::Vector2f dir = normalise(playerCentre - getCentre());

			if (lengthSqr(dir) > 0.000001f)
				facingDir = dir;

			const float distSq = lengthSqr(playerCentre - getCentre());
			if (distSq > visionRange * visionRange ||
				!lineOfSight(getCentre(), playerCentre, obstacles))
			{
				turretLockedOn = false;
			}
		}
		else
		{
			if (turretMode == TurretMode::Spin)
			{
				scanAngleDeg += scanDPS * dt;
				if (scanAngleDeg >= 360.0f)
					scanAngleDeg -= 360.0f;
			}
			else
			{
				scanAngleDeg += scanDir * scanDPS * dt;

				if (scanAngleDeg > scanMaxDeg)
				{
					scanAngleDeg = scanMaxDeg;
					scanDir = -1.0f;
				}
				else if (scanAngleDeg < scanMinDeg)
				{
					scanAngleDeg = scanMinDeg;
					scanDir = 1.0f;
				}
			}

			const float worldAngleDeg = baseAngleDeg + scanAngleDeg;
			const float rad = worldAngleDeg * PI / 180.0f;
			facingDir = { std::cos(rad), std::sin(rad) };
		}

		updateVisionCone();

		if (turretLockedOn)
			e_visionCone.setFillColor(sf::Color(255, 30, 30, 110));
		else
			e_visionCone.setFillColor(sf::Color(255, 255, 0, 70));

		return;
	}

	if (e_patrolPoints.empty())
		return;

	// Moves the enemy while preventing wall clipping
	auto moveWithCollisions = [&](sf::Vector2f delta)
	{
		const sf::Vector2f start = e_body.getPosition();

		auto collidesAny = [&](const sf::FloatRect& r)
		{
			for (const auto& o : obstacles)
			{
				if (r.intersects(o.rect()))
					return true;
			}
			return false;
		};
		// Move X
		{
			sf::Vector2f p = start;
			p.x += delta.x;
			e_body.setPosition(p);
			if (collidesAny(e_body.getGlobalBounds()))
				e_body.setPosition(start);
		}
		// Move Y
		{
			const sf::Vector2f afterX = e_body.getPosition();
			sf::Vector2f p = afterX;
			p.y += delta.y;
			e_body.setPosition(p);
			if (collidesAny(e_body.getGlobalBounds()))
				e_body.setPosition(afterX);
		}
	};

	bool seesPlayerNow = playerInVisionCone(playerCentre, playerSneaking, obstacles);

	//  ALERTNESS 
	if (seesPlayerNow)
	{
		lastKnownPlayerPos = playerCentre;

		const float dist = std::sqrt(lengthSqr(playerCentre - getCentre()));
		const float distFactor = 1.0f - std::clamp(dist / visionRange, 0.0f, 1.0f);
		const float postureFactor = playerSneaking ? 0.55f : 1.0f;

		const float build = alertBuildRate * (0.35f + distFactor * 0.65f) * postureFactor;
		alertness += build * dt;
	}
	else
	{
		alertness -= alertDrainRate * dt;
	}

	alertness = std::clamp(alertness, 0.0f, 1.0f);
	fullyAlerted = (alertness >= 0.6f);

	//  STATE TRANSITIONS 
	if (fullyAlerted && seesPlayerNow)
	{
		aiState = AIState::Chase;
		investigateTimer = investigateDuration;
	}
	else if (!fullyAlerted && alertness > 0.0f && aiState == AIState::Patrol)
	{
		aiState = AIState::Suspicious;
	}
	else if (aiState == AIState::Chase && !seesPlayerNow)
	{
		aiState = AIState::Investigate;
		investigateTarget = lastKnownPlayerPos;
		investigateTimer = investigateDuration;
	}
	else if ((aiState == AIState::Suspicious || aiState == AIState::Investigate) && seesPlayerNow && fullyAlerted)
	{
		aiState = AIState::Chase;
		investigateTimer = investigateDuration;
	}
	else if (aiState == AIState::Suspicious && alertness <= 0.0f)
	{
		aiState = AIState::Return;
	}
	else if (aiState == AIState::Return && seesPlayerNow && fullyAlerted)
	{
		aiState = AIState::Chase;
		investigateTimer = investigateDuration;
	}

	if (aiState != AIState::Patrol && previousState == AIState::Patrol)
	{
		savedPatrolPoint = currentPoint;
	}

	//  MOVEMENT / BEHAVIOUR 
	if (aiState == AIState::Patrol)
	{
		const sf::Vector2f pos = e_body.getPosition();
		const sf::Vector2f target = e_patrolPoints[currentPoint];

		sf::Vector2f toTarget = target - pos;
		const float distTo = lengthSqr(toTarget);

		if (distTo <= reachRadius * reachRadius)
		{
			currentPoint = (currentPoint + 1) % e_patrolPoints.size();
		}
		else
		{
			const sf::Vector2f dir = normalise(toTarget);

			if (lengthSqr(dir) > 0.000001f)
				facingDir = dir;

			const sf::Vector2f delta = dir * speedPPS * dt;
			moveWithCollisions(delta);
		}
	}
	else if (aiState == AIState::Suspicious)
	{
		// Stop and face the player's last seen direction while suspicion builds/drains.
		sf::Vector2f dir = normalise(lastKnownPlayerPos - getCentre());
		if (lengthSqr(dir) > 0.000001f)
			facingDir = dir;
	}
	else if (aiState == AIState::Chase)
	{
		const sf::Vector2f pos = getCentre();;
		const sf::Vector2f target = playerCentre;

		sf::Vector2f toTarget = target - pos;
		if (lengthSqr(toTarget) > 0.0001f)
		{
			sf::Vector2f dir = normalise(toTarget);
			if (lengthSqr(dir) > 0.000001f)
				facingDir = dir;

			moveWithCollisions(dir * chaseSpeedPPS * dt);
		}
	}
	else if (aiState == AIState::Investigate)
	{
		const sf::Vector2f pos = e_body.getPosition();
		sf::Vector2f toTarget = investigateTarget - pos;
		const float distTo = lengthSqr(toTarget);

		if (distTo <= reachRadius * reachRadius)
		{
			investigateTimer -= dt;

			// Look around while checking the corner / last known spot.
			float spin = 90.0f * dt;
			facingDir = rotate(facingDir, spin * PI / 180.0f);

			if (investigateTimer <= 0.0f)
			{
				aiState = AIState::Return;
			}
		}
		else
		{
			sf::Vector2f dir = normalise(toTarget);

			if (lengthSqr(dir) > 0.000001f)
				facingDir = dir;

			const sf::Vector2f delta = dir * returnSpeedPPS * dt;
			moveWithCollisions(delta);
		}
	}
	else if (aiState == AIState::Return)
	{
		const sf::Vector2f pos = e_body.getPosition();
		const sf::Vector2f target = e_patrolPoints[savedPatrolPoint];

		sf::Vector2f toTarget = target - pos;
		const float distTo = lengthSqr(toTarget);

		if (distTo <= reachRadius * reachRadius)
		{
			currentPoint = savedPatrolPoint;
			aiState = AIState::Patrol;
		}
		else
		{
			const sf::Vector2f dir = normalise(toTarget);

			if (lengthSqr(dir) > 0.000001f)
				facingDir = dir;

			const sf::Vector2f delta = dir * returnSpeedPPS * dt;
			moveWithCollisions(delta);
		}
	}

	// Save which patrol point to resume from when leaving patrol.
	if ((aiState == AIState::Suspicious || aiState == AIState::Chase || aiState == AIState::Investigate) &&
		savedPatrolPoint >= e_patrolPoints.size())
	{
		savedPatrolPoint = currentPoint;
	}

    updateVisionCone();

	//  CONE COLOUR 
	if (fullyAlerted)
	{
		e_visionCone.setFillColor(sf::Color(255, 60, 60, 90));// red
	}
	else if (alertness > 0.0f)
	{
		e_visionCone.setFillColor(sf::Color(255, 220, 0, 90));// yellow
	}
	else
	{
		e_visionCone.setFillColor(sf::Color(0, 255, 0, 70));// green
	}

	const bool moving = std::abs(facingDir.x) > 0.0001f || std::abs(facingDir.y) > 0.0001f;

	// Updates animation frame based on movement
	if (moving)
	{
		animTimer += dt;
		const float fps = 8.0f;
		const float spf = 1.0f / fps;

		while (animTimer >= spf)
		{
			animTimer -= spf;
			animFrame = (animFrame + 1) % FRAME_COUNT;
		}
	}
	else
	{
		animFrame = 0;
		animTimer = 0.0f;
	}

	// Row selection on the sprite sheet 
	int row = 0;
	if (std::abs(facingDir.x) > std::abs(facingDir.y))
		row = (facingDir.x > 0.0f) ? 1 : 3; // right : left
	else
		row = (facingDir.y > 0.0f) ? 0 : 2; // down : up

	e_sprite.setTextureRect({ animFrame * FRAME_W, row * FRAME_H, FRAME_W, FRAME_H });
	e_sprite.setPosition(e_body.getPosition());
}



// Draws the enemy vision cone and then draws either the sprite or fallback hitbox.
void Enemy::render(sf::RenderWindow& window) const
{
	window.draw(e_visionCone);
	if (e_sprite.getTexture())
		window.draw(e_sprite);
	else
		window.draw(e_body);
}

// Makes non-turret enemies investigate a sound source and raises their alertness.
void Enemy::hearSound(sf::Vector2f soundPos)
{
	if (type == EnemyType::Turret)
		return;

	investigateTarget = soundPos;
	investigateTimer = investigateDuration;
	aiState = AIState::Investigate;

	sf::Vector2f dir = normalise(soundPos - getCentre());
	if (lengthSqr(dir) > 0.000001f)
		facingDir = dir;

	alertness = std::max(alertness, 0.35f);
}

// Public wrapper that reports whether the enemy currently has line-of-sight vision on the player.
bool Enemy::canSeePlayer(sf::Vector2f playerCentre, bool playerSneaking, const std::vector<Obstacle>& obstacles) const
{
	return playerInVisionCone(playerCentre, playerSneaking, obstacles);
}

// Handles turret firing cooldown and returns true when the turret can shoot the visible player.
bool Enemy::turretTryShoot(float dt, sf::Vector2f playerCentre, const std::vector<Obstacle>& obstacles)
{
	if (type != EnemyType::Turret)
		return false;

	turretShootTimer -= dt;

	if (!turretLockedOn)
		return false;

	if (turretShootTimer > 0.0f)
		return false;

	if (!lineOfSight(getCentre(), playerCentre, obstacles))
		return false;

	turretShootTimer = turretShootCooldown;
	return true;
}

// Converts a vector to unit length, returning zero if the vector is too small.
sf::Vector2f Enemy::normalise(sf::Vector2f v)
{
	const float len2 = lengthSqr(v);
	if (len2 <= 0.000001f) 
	{
		return { 0.0f, 0.0f };
	}
	const float inv = 1.0f / std::sqrt(len2);
	return { v.x * inv, v.y * inv };
}

// Returns the enemy hitbox bounds for collision checks.
sf::FloatRect Enemy::getBounds() const
{
	return e_body.getGlobalBounds();
}
