#include "Player.h"
#include <cmath>
#include <algorithm>
#include "Enemy.h"

// Creates the player, sets up the hitbox, places it around the start point, and assigns the sprite texture.
Player::Player(sf::Vector2f startPos, const sf::Texture& tex)
{
	const float size = 32.0f;
	p_body.setSize({ size, size });
	p_body.setPosition(startPos.x - size * 0.5f, startPos.y - size * 0.5f);

	p_sprite.setTexture(tex);
	p_sprite.setTextureRect({ 0,0,256,256 });
	p_sprite.setScale(0.125f, 0.125f);
}

// Reads keyboard input, moves the player with collision handling, updates animation, sneaking, and sound level.
void Player::update(float dt, sf::Vector2u windowSize, const std::vector<Obstacle>& obstacles)
{
	sf::Vector2f dir(0.0f, 0.0f);

	const bool up = sf::Keyboard::isKeyPressed(sf::Keyboard::W) || sf::Keyboard::isKeyPressed(sf::Keyboard::Up);
	const bool down = sf::Keyboard::isKeyPressed(sf::Keyboard::S) || sf::Keyboard::isKeyPressed(sf::Keyboard::Down);
	const bool left = sf::Keyboard::isKeyPressed(sf::Keyboard::A) || sf::Keyboard::isKeyPressed(sf::Keyboard::Left);
	const bool right = sf::Keyboard::isKeyPressed(sf::Keyboard::D) || sf::Keyboard::isKeyPressed(sf::Keyboard::Right);

	if (up) dir.y -= 1.0f;
	if (down) dir.y += 1.0f;
	if (left) dir.x -= 1.0f;
	if (right) dir.x += 1.0f;

	dir = normalise(dir);

	const bool moving = (dir.x != 0.0f || dir.y != 0.0f);

	if (moving)
	{
		p_facingDir = dir;

		if (std::abs(dir.x) > std::abs(dir.y))
			animationRow = (dir.x > 0) ? 2 : 3;
		else
			animationRow = (dir.y > 0) ? 0 : 1;
	}

	

	const bool sneak = sf::Keyboard::isKeyPressed(sf::Keyboard::LShift) ||
		sf::Keyboard::isKeyPressed(sf::Keyboard::RShift);

	p_isSneaking = sneak;

	const sf::Vector2f size = p_body.getSize();
	const float currentSpeed = p_isSneaking ? sneakSpeedPPS : speedPPS; // Changes speed depending on if player is sneaking or not 
	const sf::Vector2f delta = dir * currentSpeed * dt;
	const sf::Vector2f start = p_body.getPosition();

	// Move X
	{
		sf::Vector2f pos = start;
		pos.x += delta.x;
		pos.x = std::clamp(pos.x, 0.0f, static_cast<float>(windowSize.x) - size.x);
		p_body.setPosition(pos);

		if (collidesObs(p_body.getGlobalBounds(), obstacles))
			p_body.setPosition(start);
	}

	// Move Y
	{
		const sf::Vector2f afterX = p_body.getPosition();
		sf::Vector2f pos = afterX;
		pos.y += delta.y;
		pos.y = std::clamp(pos.y, 0.0f, static_cast<float>(windowSize.y) - size.y);
		p_body.setPosition(pos);

		if (collidesObs(p_body.getGlobalBounds(), obstacles))
			p_body.setPosition(afterX);
	}

	if (moving)
	{
		animationTimer += dt;
		const float fps = 10.0f;
		const float spf = 1.0f / fps;

		while (animationTimer >= spf)
		{
			animationTimer -= spf;
			animationFrame = (animationFrame + 1) % 4; // 4 frames across
		}

		p_sprite.setTextureRect({ animationFrame * 256, animationRow * 256, 256, 256 });
	}
	else
	{
		animationFrame = 0;
		p_sprite.setTextureRect({ 0, animationRow * 256, 256, 256 });
		animationTimer = 0.0f;
	}

	p_isMoving = moving;

	// Sound detection set up
	if (!moving)
	{
		p_soundLevel = 0.0f;
	}
	else if (p_isSneaking)
	{
		p_soundLevel = 33.3f; // quiet while shifting
	}
	else
	{
		p_soundLevel = 66.6f; // loud while walking
	}

	// Keep sprite on top of hitbox
	p_sprite.setPosition(p_body.getPosition());
}

// Draws the player sprite to the game window.
void Player::render(sf::RenderWindow& window) const
{
	window.draw(p_sprite);
}

// Converts a vector to unit length, returning zero if the vector is too small.
sf::Vector2f Player::normalise(sf::Vector2f v)
{
	const float lenSq = v.x * v.x + v.y * v.y;
	if (lenSq <= 0.000001f) return { 0.0f, 0.0f };

	const float invLen = 1.0f / std::sqrt(lenSq);
	return { v.x * invLen, v.y * invLen };
}
// Tests whether a rectangle intersects any obstacle.
bool Player::collidesObs(const sf::FloatRect r, const std::vector<Obstacle>& obstacles)
{
	for (const auto& o : obstacles)
	{
		if (r.intersects(o.rect()))
		{
			return true;
		}
	}
	return false;
}

// Returns the player hitbox bounds for collision or detection checks.
sf::FloatRect Player::getBounds() const
{
	return p_body.getGlobalBounds();
}

// Moves both the player hitbox and sprite to the given position.
void Player::setPosition(sf::Vector2f pos)
{
	p_body.setPosition(pos);
	p_sprite.setPosition(pos);
}

// Returns whether the player is currently sneaking.
bool Player::isSneaking() const
{
	return p_isSneaking;
}

// Returns the player's current health.
int Player::getHealth() const
{
	return p_health;
}

// Returns the player's maximum health.
int Player::getMaxHealth() const
{
	return p_maxHealth;
}

// Returns the player's current sound level for enemy hearing detection.
float Player::getSoundLevel() const
{
	return p_soundLevel;
}

// Reduces player health by the given amount and clamps it at zero.
void Player::takeDamage(int amount)
{
	p_health -= amount;
	if (p_health < 0)
		p_health = 0;
}

// Returns the direction the player last moved or faced.
sf::Vector2f Player::getFacingDir() const
{
	return p_facingDir;
}

// Restores the player's health back to maximum.
void Player::resetHealth()
{
	p_health = p_maxHealth;
}

// Returns the world position at the centre of the player hitbox.
sf::Vector2f Player::getCentre() const
{
	return p_body.getPosition() + p_body.getSize() * 0.5f;
}


