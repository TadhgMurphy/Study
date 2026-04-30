#include "Game.h"

// Constructor: creates the full-screen window, loads textures/audio, sets up UI/HUD, lighting, and loads the first level.
Game::Game() : m_window(sf::VideoMode::getDesktopMode(), "Orbital Silence", sf::Style::Fullscreen)
, m_player({ 640.0f, 360.0f }, m_playerTex), m_state(GameState::MainMenu)
{
	m_window.setVerticalSyncEnabled(true);

	//m_font.loadFromFile("assets/fonts/Roboto-Regular.ttf");
	m_hud.init();
	if (!m_hud.init())
	{
		std::cout << "Failed to init HUD\n";
	}
	m_ui.init();
	if (!m_ui.init())
	{
		std::cout << "Failed to init UI\n";
	}

	wallTexture.loadFromFile("assets/images/walltexture.jpg");
	floorTexture.loadFromFile("assets/images/floortexture2.jpg");
	/*m_keyTex.loadFromFile("assets/images/KeyCard.png");
	m_exitLockedTex.loadFromFile("assets/images/ExitLocked.png");
	m_exitUnlockedTex.loadFromFile("assets/images/ExitUnlocked.jpg");*/
	m_ambientMusic.openFromFile("assets/audio/AmbientMusic.ogg");

	m_playerTex.loadFromFile("assets/images/SpaceMan.png");
	m_playerTex.setSmooth(false);

	if (!m_enemyTex.loadFromFile("assets/images/patroller.png"))
	{
		std::cout << "Failed to load enemy texture\n";
	}
	m_enemyTex.setSmooth(false);

	if (!m_ambientMusic.openFromFile("assets/audio/AmbientMusic.ogg"))
	{
		std::cout << "Failed to load ambient audio\n";
	}
	else
	{
		m_ambientMusic.setLoop(true);
		m_ambientMusic.setVolume(20.0f);
		m_ambientMusic.play();
	}

	if (!m_keyTex.loadFromFile("assets/images/KeyCard.png"))
	{
		std::cout << "Failed to load key texture\n";
	}

	if (!m_exitLockedTex.loadFromFile("assets/images/ExitLocked2.png"))
	{
		std::cout << "Failed to load locked exit texture\n";
	}

	if (!m_exitUnlockedTex.loadFromFile("assets/images/ExitUnlocked.png"))
	{
		std::cout << "Failed to load unlocked exit texture\n";
	}

	m_winTile.setSize({ 32.0f, 32.0f });
	m_winTile.setTexture(&m_exitLockedTex);

	m_keyItem.setSize({ 20.0f,20.0f });
	m_keyItem.setTexture(&m_keyTex);
	//initHUD();

	m_worldView = m_window.getDefaultView();
	m_uiView = m_window.getDefaultView();
	applyLetterboxView();

	m_lightOverlay.setSize({ VIRTUAL_W, VIRTUAL_H });
	m_lightOverlay.setPosition(0.0f, 0.0f);
	m_lightOverlay.setFillColor(sf::Color::White);

	const std::string lightFrag = R"(
	uniform vec2 lightPos;
	uniform float radius;
	uniform float softness;
	uniform vec2 screenSize;

	void main()
	{
		vec2 screenPos = vec2(gl_FragCoord.x, screenSize.y - gl_FragCoord.y);
		float dist = distance(screenPos, lightPos);
		float alpha = smoothstep(radius, radius + softness, dist);

		gl_FragColor = vec4(0.0, 0.0, 0.0, alpha * 0.92);
	}
	)";

	m_lightShaderLoaded = m_lightShader.loadFromMemory(lightFrag, sf::Shader::Fragment);

	if (!m_lightShaderLoaded)
	{
		std::cout << "Failed to load light shader\n";
	}

	m_levels = buildLevels();
	//m_levels = loadLevelsFromFolder("levels/");
	loadLevel(0);
}

// Runs the main game loop while the window is open. Each loop processes events, updates logic using delta time, and renders a frame.
void Game::run()
{
	sf::Clock clock;

	while (m_window.isOpen())
	{
		processEvents();

		const float dt = clock.restart().asSeconds();
		update(dt);

		render();
	}
}

// Handles player input and window events, including menu clicks, resizing, closing the game, and throwing distraction objects.
void Game::processEvents()
{
	sf::Event event{};
	while (m_window.pollEvent(event))
	{
		if (event.type == sf::Event::Closed)
			m_window.close();

		if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Escape)
			m_window.close();

		if (event.type == sf::Event::Resized)
		{
			applyLetterboxView();
		}

		if (event.type == sf::Event::MouseButtonPressed &&
			event.mouseButton.button == sf::Mouse::Left)
		{
			sf::Vector2i pixelPos(event.mouseButton.x, event.mouseButton.y);
			sf::Vector2f uiPos = m_window.mapPixelToCoords(pixelPos, m_uiView);

			if (m_state == GameState::MainMenu)
			{
				if (m_ui.isStartClicked(uiPos))
				{
					startGame();
				}
			}
			else if (m_state == GameState::Win)
			{
				if (m_ui.isWinMenuClicked(uiPos))
				{
					m_currentLevel = 0;
					m_state = GameState::MainMenu;
				}
			}
			else if (m_state == GameState::Lose)
			{
				if (m_ui.isLoseMenuClicked(uiPos))
				{
					m_currentLevel = 0;
					m_player.resetHealth();
					loadLevel(0);
					m_state = GameState::MainMenu;
				}
			}
		}

		if (m_state == GameState::Playing &&
			event.type == sf::Event::KeyPressed &&
			event.key.code == sf::Keyboard::E)
		{
			ThrownObject obj;
			obj.shape.setRadius(5.0f);
			obj.shape.setOrigin(5.0f, 5.0f);
			obj.shape.setFillColor(sf::Color::Cyan);
			obj.shape.setPosition(m_player.getCentre());

			obj.velocity = m_player.getFacingDir() * 450.0f;
			obj.lifetime = 0.6f;
			m_thrownObjects.push_back(obj);
			/*SoundEvent s;
			s.pos = m_player.getCentre(); 
			s.radius = 260.0f;
			m_soundEvents.push_back(s);*/
		}
	}
}

// Updates all active gameplay systems for one frame: player, enemies, turrets, health, key/exit logic, thrown objects, and sound alerts.
void Game::update(float dt)
{
	if (m_state != GameState::Playing)
		return;

	m_player.update(dt, { (unsigned)VIRTUAL_W, (unsigned)VIRTUAL_H }, obstacles);

	if (m_player.getHealth() <= 0)
	{
		m_state = GameState::Lose;
		return;
	}

	const bool playerSneaking = m_player.isSneaking();

	for (auto& enemy : m_patrolEnemies)
		enemy.update(dt, m_player.getCentre(), playerSneaking, obstacles);

	for (auto& enemy : m_patrolEnemies)
	{
		if (enemy.isFullyAlerted())
		{
			if (enemy.getBounds().intersects(m_player.getBounds()))
			{
				m_player.takeDamage(1);
			}
		}
	}

	for (auto& turret : m_turretEnemies)
	{
		turret.update(dt, m_player.getCentre(), playerSneaking, obstacles);

		if (turret.turretTryShoot(dt, m_player.getCentre(), obstacles))
		{
			m_player.takeDamage(10);

			TurretShotVisual shot;
			shot.beam = sf::VertexArray(sf::Lines, 2);

			shot.beam[0].position = turret.getCentre();
			shot.beam[0].color = sf::Color::Red;

			shot.beam[1].position = m_player.getCentre();
			shot.beam[1].color = sf::Color::Yellow;

			shot.lifetime = 0.08f;
			m_turretShots.push_back(shot);
		}
	}
	for (auto& shot : m_turretShots)
	{
		shot.lifetime -= dt;
	}

	m_turretShots.erase(
		std::remove_if(m_turretShots.begin(), m_turretShots.end(),
			[](const TurretShotVisual& shot)
			{
				return shot.lifetime <= 0.0f;
			}),
		m_turretShots.end()
	);

	if (m_state == GameState::MainMenu)
		m_ambientMusic.setVolume(m_menuVolume);
	else if (m_state == GameState::Playing)
		m_ambientMusic.setVolume(m_gameVolume);
	else if (m_state == GameState::Win)
		m_ambientMusic.setVolume(18.0f);

	const LevelData& lvl = m_levels[m_currentLevel];

	if (lvl.hasKey && !m_hasKey)
	{
		if (m_player.getBounds().intersects(m_keyItem.getGlobalBounds()))
		{
			m_hasKey = true;
			m_winTile.setTexture(&m_exitUnlockedTex);
		}
	}

	if (m_player.getBounds().intersects(m_winTile.getGlobalBounds()))
	{
		if (!lvl.hasKey || m_hasKey)
		{
			if (m_currentLevel + 1 < m_levels.size())
			{
				loadLevel(m_currentLevel + 1);
			}
			else
			{
				m_state = GameState::Win;
			}
		}
	}

	for (auto& obj : m_thrownObjects)
	{
		if (!obj.hasLanded)
		{
			obj.shape.move(obj.velocity * dt);
			obj.lifetime -= dt;

			if (collidesObs(obj.shape.getGlobalBounds()) || obj.lifetime <= 0.0f)
			{
				obj.hasLanded = true;

				SoundEvent s;
				s.pos = obj.shape.getPosition();
				s.radius = 260.0f;
				s.lifetime = 0.2f;
				m_soundEvents.push_back(s);
			}
			/*if (obj.lifetime <= 0.0f)
			{
				obj.hasLanded = true;
				
				SoundEvent s;
				s.pos = obj.shape.getPosition();
				s.radius = 260.0f;
				s.lifetime = 0.2f;
				m_soundEvents.push_back(s);
			}*/
		}
	}

	m_thrownObjects.erase(
		std::remove_if(m_thrownObjects.begin(), m_thrownObjects.end(),
			[](const ThrownObject& obj)
			{
				return obj.hasLanded;
			}),
		m_thrownObjects.end());

	for (auto& s : m_soundEvents)
	{
		for (auto& enemy : m_patrolEnemies)
		{
			sf::FloatRect bounds = enemy.getBounds();
			sf::Vector2f enemyCentre(
				bounds.left + bounds.width * 0.5f,
				bounds.top + bounds.height * 0.5f
			);

			sf::Vector2f toSound = s.pos - enemyCentre;
			float distSq = toSound.x * toSound.x + toSound.y * toSound.y;

			if (distSq <= s.radius * s.radius)
			{
				enemy.hearSound(s.pos);
			}
		}

		s.lifetime -= dt;
	}

	m_soundEvents.erase(
		std::remove_if(m_soundEvents.begin(), m_soundEvents.end(),
			[](const SoundEvent& s) { return s.lifetime <= 0.0f; }),
		m_soundEvents.end());
}

// Draws the current game state. The Playing state renders the tile map, objects, enemies, lighting shader, and HUD.
void Game::render()
{
	m_window.clear(sf::Color(15, 15, 20));

	if (m_state == GameState::MainMenu)
	{
		m_ui.renderMainMenu(m_window, m_uiView);
	}

	else if (m_state == GameState::Playing)
	{
		m_window.setView(m_worldView);

		const LevelData& lvl = m_levels[m_currentLevel];

		for (int y = 0; y < LEVEL_MAP_HEIGHT; y++)
		{
			for (int x = 0; x < LEVEL_MAP_WIDTH; x++)
			{
				sf::RectangleShape tile({ (float)LEVEL_TILE_SIZE, (float)LEVEL_TILE_SIZE });
				tile.setPosition(x * LEVEL_TILE_SIZE, y * LEVEL_TILE_SIZE);

				if (lvl.tiles[y][x] == 0)
					tile.setTexture(&floorTexture);
				else
					tile.setTexture(&wallTexture);

				m_window.draw(tile);
			}
		}
		// Checks if the level has a key item required to complete the level and draws it 
		if (lvl.hasKey && !m_hasKey)
		{
			m_window.draw(m_keyItem);
		}

		m_window.draw(m_winTile);
		m_player.render(m_window);
		for (const auto& enemy : m_patrolEnemies)
			enemy.render(m_window);

		for (const auto& turret : m_turretEnemies)
			turret.render(m_window);

		for (const auto& shot : m_turretShots)
			m_window.draw(shot.beam);

		for (const auto& obj : m_thrownObjects)
			m_window.draw(obj.shape);
		
		

		if (m_lightShaderLoaded)
		{
			const sf::Vector2f playerCentreWorld = m_player.getCentre();
			const sf::Vector2i playerCentrePixel = m_window.mapCoordsToPixel(playerCentreWorld, m_worldView);

			m_lightShader.setUniform("lightPos",
				sf::Glsl::Vec2(static_cast<float>(playerCentrePixel.x), static_cast<float>(playerCentrePixel.y)));

			m_lightShader.setUniform("radius", m_lightRadius);
			m_lightShader.setUniform("softness", m_lightSoftness);

			const sf::Vector2u winSize = m_window.getSize();
			m_lightShader.setUniform("screenSize",
				sf::Glsl::Vec2(static_cast<float>(winSize.x), static_cast<float>(winSize.y)));

			/*const sf::Vector2f playerCentre = m_player.getCentre();

			m_lightShader.setUniform("lightPos", playerCentre);
			m_lightShader.setUniform("radius", m_lightRadius);
			m_lightShader.setUniform("softness", m_lightSoftness);
			m_lightShader.setUniform("screenSize", sf::Glsl::Vec2(VIRTUAL_W, VIRTUAL_H));*/

			m_window.setView(m_worldView);
			m_window.draw(m_lightOverlay, &m_lightShader);
		}

		m_hud.render(m_window, m_uiView, m_player);
		//renderHUD();
	}

	else if (m_state == GameState::Win)
	{
		m_window.setView(m_uiView);
		m_window.clear(sf::Color(10, 10, 14));

		m_ui.renderWinScreen(m_window, m_uiView);
		/*m_window.draw(m_winText);
		m_window.draw(m_winToMenuButton);
		m_window.draw(m_winToMenuText);*/
	}

	else if (m_state == GameState::Lose)
	{
		m_window.setView(m_uiView);
		m_ui.renderLoseScreen(m_window, m_uiView);
	}
	m_window.display();
}

//void Game::initMenu()
//{
//	m_titleText.setFont(m_font);
//	m_titleText.setString("Orbital Silence");
//	m_titleText.setCharacterSize(64);
//	m_titleText.setPosition(430.0f, 150.0f);
//
//	m_startButton.setSize({ 320.0f, 90.0f });
//	m_startButton.setPosition(480.0f, 360.0f);
//	m_startButton.setFillColor(sf::Color(80, 80, 90));
//
//	m_startText.setFont(m_font);
//	m_startText.setString("Start Game");
//	m_startText.setCharacterSize(36);
//	m_startText.setPosition(m_startButton.getPosition().x + 70.0f, m_startButton.getPosition().y + 22.0f);
//}
//
//void Game::initWinScreen()
//{
//	m_winText.setFont(m_font);
//	m_winText.setString("YOU WIN");
//	m_winText.setCharacterSize(72);
//	m_winText.setPosition(490.0f, 180.0f);
//
//	m_winToMenuButton.setSize({ 360.0f,90.0f });
//	m_winToMenuButton.setPosition(460.0f, 380.0f);
//	m_winToMenuButton.setFillColor(sf::Color(80, 80, 90));
//
//	m_winToMenuText.setFont(m_font);
//	m_winToMenuText.setString("Main Menu");
//	m_winToMenuText.setCharacterSize(36);
//	m_winToMenuText.setPosition(m_winToMenuButton.getPosition().x + 85.0f, m_winToMenuButton.getPosition().y + 22.0f);
//
//}

void Game::startGame()
{
	m_currentLevel = 0;
	m_player.resetHealth();
	loadLevel(0);

	m_ambientMusic.stop();
	m_ambientMusic.play();
	m_ambientMusic.setVolume(m_gameVolume);

	m_state = GameState::Playing;
}

// Reloads the current level from its stored level data.
void Game::resetLevel()
{
	loadLevel(m_currentLevel);
}
// Compare screen ratio to game ratio
void Game::applyLetterboxView()
{
	const sf::Vector2u win = m_window.getSize();
	const float windowRatio = (float)win.x / (float)win.y;
	const float viewRatio = VIRTUAL_W / VIRTUAL_H;

	float vpW = 1.0f, vpH = 1.0f;
	float vpX = 0.0f, vpY = 0.0f;

	// Adds black bars to the left and right of the window if the screen is wider than the game
	if (windowRatio > viewRatio)
	{
		vpW = viewRatio / windowRatio;
		vpX = (1.0f - vpW) * 0.5f;
	}
	// Adds black bars to the top and bottom of the window if the screen is taller than the game
	else if (windowRatio < viewRatio)
	{
		vpH = windowRatio / viewRatio;
		vpY = (1.0f - vpH) * 0.5f;
	}

	m_worldView.setSize(VIRTUAL_W, VIRTUAL_H); // Defines the game world size
	m_worldView.setCenter(VIRTUAL_W * 0.5f, VIRTUAL_H * 0.5f); // Centers the camera
	m_worldView.setViewport({ vpX,vpY,vpW,vpH }); // Controls how the view fits inside the window

	m_uiView = m_worldView;

	m_lightOverlay.setSize({ VIRTUAL_W, VIRTUAL_H });
	m_lightOverlay.setPosition(0.0f, 0.0f);
}

// Loads all level-specific data for the selected level, including map collisions, player spawn, goal/key placement, and enemies.
void Game::loadLevel(std::size_t index)
{
	m_currentLevel = index;
	const LevelData& lvl = m_levels[m_currentLevel];

	buildObstaclesFromTiles();

	/*m_player.setPosition(lvl.playerSpawn);
	m_winTile.setPosition(lvl.goalPos);

	m_hasKey = false;
	m_keyItem.setPosition(lvl.keyPos);*/

	m_player.setPosition(lvl.playerSpawn);
	m_hasKey = false;
	if (lvl.hasKey)
		m_winTile.setTexture(&m_exitLockedTex);
	else
		m_winTile.setTexture(&m_exitUnlockedTex);

	if (lvl.randomGoal)
		m_winTile.setPosition(getRamndomFloorTile(lvl));
	else
		m_winTile.setPosition(lvl.goalPos);

	if (lvl.hasKey)
	{
		if (lvl.randomKey)
		{
			sf::Vector2f keyPos;
			do
			{
				keyPos = getRamndomFloorTile(lvl);
			} 
			while (
				static_cast<int>(keyPos.x / LEVEL_TILE_SIZE) == static_cast<int>(m_winTile.getPosition().x / LEVEL_TILE_SIZE) &&
				static_cast<int>(keyPos.y / LEVEL_TILE_SIZE) == static_cast<int>(m_winTile.getPosition().y / LEVEL_TILE_SIZE)
			);

			m_keyItem.setPosition(keyPos);
		}

		else
		{
			m_keyItem.setPosition(lvl.keyPos);
		}
	}

	m_patrolEnemies.clear();
	for (const auto& p : lvl.patrols)
	{
		Enemy e(p.startPos, p.patrolPoints, m_enemyTex);
		e.setSpeed(p.speed);
		m_patrolEnemies.push_back(e);
	}

	m_turretEnemies.clear();
	for (const auto& t : lvl.turrets)
	{
		Enemy e(t.pos, m_enemyTex);
		if (t.sweep)
			e.setTurretSweep(t.baseDeg, t.minOffsetDeg, t.maxOffsetDeg, t.scanSpeed);
		else
			e.setTurretScan(t.scanSpeed);

		m_turretEnemies.push_back(e);
	}
}

// Builds the obstacle list by turning every wall tile in the current level map into a rectangular collision object.
void Game::buildObstaclesFromTiles()
{
	obstacles.clear();

	const LevelData& lvl = m_levels[m_currentLevel];

	for (int y = 0; y < LEVEL_MAP_HEIGHT; y++)
	{
		for (int x = 0; x < LEVEL_MAP_WIDTH; x++)
		{
			if (lvl.tiles[y][x] == 1)
			{
				obstacles.push_back({
					x * (float)LEVEL_TILE_SIZE,
					y * (float)LEVEL_TILE_SIZE,
					(float)LEVEL_TILE_SIZE,
					(float)LEVEL_TILE_SIZE
					});
			}
		}
	}
}

// Returns a random empty floor tile that is not already occupied by important level objects.
sf::Vector2f Game::getRamndomFloorTile(const LevelData& lvl) const
{
	static std::random_device rd;
	static std::mt19937 gen(rd());

	std::vector<sf::Vector2f> validTiles;

	for (int y = 1; y < LEVEL_MAP_HEIGHT - 1; y++)
	{
		for (int x = 1; x < LEVEL_MAP_WIDTH - 1; x++)
		{
			if (lvl.tiles[y][x] == 0)
			{
				sf::Vector2f pos(x * LEVEL_TILE_SIZE, y * LEVEL_TILE_SIZE);

				if (!isOccupiedTile(pos, lvl))
				{
					validTiles.push_back(pos);
				}
			}
		}
	}
	if (validTiles.empty())
		return{ 32.0f,32.0f };

	std::uniform_int_distribution<std::size_t> dist(0, validTiles.size() - 1);
	return validTiles[dist(gen)];
}

// Compares a position against player and enemy start tiles to prevent random key/goal placement on top of them.
bool Game::isOccupiedTile(const sf::Vector2f& pos, const LevelData& lvl) const
{
	auto sameTile = [&](sf::Vector2f a, sf::Vector2f b)
	{
			return static_cast<int>(a.x / LEVEL_TILE_SIZE) == static_cast<int>(b.x / LEVEL_TILE_SIZE) &&
				static_cast<int>(a.y / LEVEL_TILE_SIZE) == static_cast<int>(b.y / LEVEL_TILE_SIZE);
	};

	if (sameTile(pos, lvl.playerSpawn))
		return true;

	for (const auto& p : lvl.patrols)
	{
		if (sameTile(pos, p.startPos))
			return true;
	}

	for (const auto& t : lvl.turrets)
	{
		if (sameTile(pos, t.pos))
			return true;
	}
	return false;
}

// Checks whether the supplied rectangle overlaps any obstacle in the current level.
bool Game::collidesObs(const sf::FloatRect& r) const
{
	for (const auto& o : obstacles)
	{
		if (r.intersects(o.rect()))
			return true;
	}
	return false;
}

//vec2 worldPos = vec2(gl_FragCoord.x, screenSize.y - gl_FragCoord.y);
//float dist = distance(worldPos, lightPos);
//
//// outside circle = darker
////float alpha = smoothstep(radius, radius + softness, dist);
//gl_FragColor = vec4(0.0, 0.0, 0.0, alpha * 0.92);