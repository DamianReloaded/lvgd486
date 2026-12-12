
#include "Mario.hpp"

#include <string.h>
#include <stdio.h>

namespace Mario
{

static const int PlayerMoveSpeed = FixedOne * 2;
static const int FireballSpeed = FixedOne * 4;
static const int PlayerStartX = 48;
static const int PlayerStartY = 120;

static const int PlayerMaxSpeed = FixedOne * 2;
static const int PlayerAcceleration = FixedOne / 4;
static const int PlayerAirAcceleration = FixedOne / 8;
static const int PlayerFriction = FixedOne / 3;
static const int PlayerJumpVelocity = -FixedOne * 6;
static const int Gravity = FixedOne / 4;
static const int MaximumFallSpeed = FixedOne * 5;

static const int PlayerCollisionInsetX = 3;
static const int PlayerCollisionWidth = 10;
static const int PlayerCollisionHeight = 15;

static const int JumpBufferFrames = 6;
static const int CoyoteFrames = 6;

static int FloorDiv(int value, int divisor)
{
    if (value >= 0)
        return value / divisor;

    return -((-value + divisor - 1) / divisor);
}

static int Clamp(int value, int minimum, int maximum)
{
    if (value < minimum)
        return minimum;

    if (value > maximum)
        return maximum;

    return value;
}

static int MoveTowards(int value, int target, int amount)
{
    if (value < target)
    {
        value += amount;
        if (value > target)
            value = target;
    }
    else if (value > target)
    {
        value -= amount;
        if (value < target)
            value = target;
    }

    return value;
}

static const uint16_t PlayerSpriteData[16 * 16] =
{
    0,0,0,0,0,0,4,4,4,4,0,0,0,0,0,0,
    0,0,0,0,0,4,4,4,4,4,4,0,0,0,0,0,
    0,0,0,0,4,4,4,4,4,4,4,4,0,0,0,0,
    0,0,0,0,6,6,6,14,14,6,14,0,0,0,0,0,
    0,0,0,0,6,14,6,14,14,6,14,14,14,0,0,0,
    0,0,0,0,6,14,6,6,14,14,6,14,14,14,0,0,
    0,0,0,0,6,6,14,14,14,6,6,6,0,0,0,0,
    0,0,0,0,0,0,14,14,14,14,14,0,0,0,0,0,
    0,0,0,0,0,4,4,2,4,4,0,0,0,0,0,0,
    0,0,0,0,4,4,4,2,4,4,4,0,0,0,0,0,
    0,0,0,4,4,4,4,2,4,4,4,4,0,0,0,0,
    0,0,0,6,6,4,4,4,4,6,6,0,0,0,0,0,
    0,0,6,6,6,6,0,0,6,6,6,6,0,0,0,0,
    0,0,6,6,6,6,0,0,6,6,6,6,0,0,0,0,
    0,0,6,6,0,0,0,0,0,0,6,6,0,0,0,0,
    0,0,2,2,0,0,0,0,0,0,2,2,0,0,0,0
};

static const uint16_t GoombaSpriteData[16 * 16] =
{
    0,0,0,0,0,0,0,6,6,0,0,0,0,0,0,0,
    0,0,0,0,0,6,6,6,6,6,6,0,0,0,0,0,
    0,0,0,0,6,6,6,6,6,6,6,6,0,0,0,0,
    0,0,0,6,6,6,6,6,6,6,6,6,6,0,0,0,
    0,0,6,6,6,6,6,6,6,6,6,6,6,6,0,0,
    0,0,6,6,15,15,6,6,6,6,15,15,6,6,0,0,
    0,0,6,6,15,15,6,6,6,6,15,15,6,6,0,0,
    0,0,6,6,6,6,6,6,6,6,6,6,6,6,0,0,
    0,0,0,6,6,6,6,6,6,6,6,6,6,0,0,0,
    0,0,0,0,6,6,6,6,6,6,6,6,0,0,0,0,
    0,0,0,6,6,6,6,6,6,6,6,6,6,0,0,0,
    0,0,6,6,6,6,6,6,6,6,6,6,6,6,0,0,
    0,6,6,6,6,6,0,0,0,0,6,6,6,6,0,0,
    0,6,6,6,6,0,0,0,0,0,0,6,6,6,0,0,
    0,0,2,2,0,0,0,0,0,0,0,2,2,0,0,0,
    0,2,2,2,0,0,0,0,0,0,0,2,2,2,0,0
};

static const uint16_t KoopaSpriteData[16 * 16] =
{
    0,0,0,0,0,0,0,10,10,0,0,0,0,0,0,0,
    0,0,0,0,0,10,10,10,10,10,10,0,0,0,0,0,
    0,0,0,0,10,10,10,10,10,10,10,10,0,0,0,0,
    0,0,0,10,10,10,10,10,10,10,10,10,10,0,0,0,
    0,0,10,10,10,10,10,10,10,10,10,10,10,10,0,0,
    0,0,10,10,15,15,10,10,10,10,15,15,10,10,0,0,
    0,0,10,10,15,15,10,10,10,10,15,15,10,10,0,0,
    0,0,10,10,10,10,10,10,10,10,10,10,10,10,0,0,
    0,0,0,10,10,10,10,10,10,10,10,10,10,0,0,0,
    0,0,0,0,10,10,10,10,10,10,10,10,0,0,0,0,
    0,0,0,10,10,10,10,10,10,10,10,10,10,0,0,0,
    0,0,10,10,10,10,10,10,10,10,10,10,10,10,0,0,
    0,10,10,10,10,10,0,0,0,0,10,10,10,10,0,0,
    0,10,10,10,10,0,0,0,0,0,0,10,10,10,0,0,
    0,0,2,2,0,0,0,0,0,0,0,2,2,0,0,0,
    0,2,2,2,0,0,0,0,0,0,0,2,2,2,0,0
};

static const uint16_t BossSpriteData[24 * 24] =
{
    0,0,0,0,0,0,0,0,0,12,12,12,12,12,12,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,12,12,12,12,12,12,12,12,12,12,0,0,0,0,0,0,0,
    0,0,0,0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,0,0,0,
    0,0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,0,
    0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,
    0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,
    0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,
    12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,
    12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,
    12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,
    12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,
    12,12,12,12,12,12,12,12,12,15,15,12,12,12,12,15,15,12,12,12,12,12,12,12,
    12,12,12,12,12,12,12,12,12,15,15,12,12,12,12,15,15,12,12,12,12,12,12,12,
    12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,
    0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,
    0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,
    0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,
    0,0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,0,
    0,0,0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,0,0,0,
    0,0,0,0,0,0,12,12,12,12,12,12,12,12,12,12,12,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,12,12,12,12,12,12,12,12,12,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,12,12,12,12,12,12,12,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,12,12,12,12,12,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,12,12,12,0,0,0,0,0,0,0,0,0,0,0
};

// -----------------------------------------------------------------------------
// Construction and initialization
// -----------------------------------------------------------------------------

MarioGameplay::MarioGameplay()
{
    memset(this, 0, sizeof(*this));
}

void MarioGameplay::Initialize(uint8_t* frameBuffer, int pitch,
                               SoundCallback callback, void* context)
{
    m_FrameBuffer = frameBuffer;
    m_Pitch = pitch;
    m_SoundCallback = callback;
    m_SoundContext = context;

    m_State = StateTitle;
    m_Score = 0;
    m_HighScore = 0;
    m_Coins = 0;
    m_Lives = InitialLives;
    m_Tick = 0;
    m_RandomSeed = 0x13579BDF;
    m_AttractTimer = 0;
    m_GameOverTimer = 0;
    m_DeathTimer = 0;
    m_ExtraLifeCounter = 0;
    m_CameraX = 0;
    m_PreviousCameraX = 0;
    m_GroundLevel = 11;
    m_GenerationColumn = 0;
    m_GenerationDifficulty = 0;
    m_BackgroundOffset = 0;
    m_CloudOffset = 0;
    m_AttractStartX = 0;

    m_TimeRemaining = InitialTimeSeconds;
    m_TimerFrame = 0;
    m_NextBossDistance = BossDistance;
    m_BossActive = 0;
    m_BossIndex = -1;
    m_BossSpawnTimer = 0;

    memset(&m_Player, 0, sizeof(m_Player));
    memset(m_Terrain, 0, sizeof(m_Terrain));
    memset(m_Enemies, 0, sizeof(m_Enemies));
    memset(m_CoinsPool, 0, sizeof(m_CoinsPool));
    memset(m_Fireballs, 0, sizeof(m_Fireballs));
    memset(m_Particles, 0, sizeof(m_Particles));

    for (int i = 0; i < MaxStars; ++i)
    {
        m_Stars[i].X = (i * 67 + 19) % ScreenWidth;
        m_Stars[i].Y = (i * 43 + 7) % ScreenHeight;
        m_Stars[i].Speed = 1 + (i % 3);
        m_Stars[i].Color = static_cast<uint8_t>(7 + (i % 8));
    }

    GenerateInitialTerrain();
    ResetPlayer();
}

void MarioGameplay::EmitSound(int sound)
{
    if (m_SoundCallback)
        m_SoundCallback(m_SoundContext, sound);
}

int MarioGameplay::GetState() const { return m_State; }
int MarioGameplay::GetScore() const { return m_Score; }
int MarioGameplay::GetCoins() const { return m_Coins; }
int MarioGameplay::GetLives() const { return m_Lives; }
int MarioGameplay::GetDistance() const { return m_Distance; }
int MarioGameplay::GetHighScore() const { return m_HighScore; }

int MarioGameplay::Random(int maximum)
{
    if (maximum <= 0)
        return 0;

    uint32_t value = static_cast<uint32_t>(m_RandomSeed);
    value = value * 1664525U + 1013904223U;
    m_RandomSeed = static_cast<int>(value);
    return static_cast<int>((value >> 16) % static_cast<uint32_t>(maximum));
}

int MarioGameplay::RandomRange(int minimum, int maximum)
{
    if (maximum <= minimum)
        return minimum;

    return minimum + Random(maximum - minimum + 1);
}

// -----------------------------------------------------------------------------
// Game initialization and states
// -----------------------------------------------------------------------------

void MarioGameplay::ResetPlayer()
{
    memset(&m_Player, 0, sizeof(m_Player));

    m_Player.X = PlayerStartX * FixedOne;
    m_Player.Y = PlayerStartY * FixedOne;

    m_Player.Width = PlayerCollisionWidth;
    m_Player.Height = PlayerCollisionHeight;

    m_Player.VelocityX = 0;
    m_Player.VelocityY = 0;

    m_Player.FacingRight = true;
    m_Player.Alive = true;
    m_Player.OnGround = false;

    m_Player.JumpTimer = 0;
    m_Player.JumpBufferTimer = 0;
    m_Player.CoyoteTimer = 0;
    m_Player.JumpWasDown = false;
    m_Player.FireTimer = 0;
}

void MarioGameplay::ResetGame()
{
    m_Score = 0;
    m_Coins = 0;
    m_Lives = InitialLives;
    m_Distance = 0;
    m_Tick = 0;
    m_DeathTimer = 0;
    m_ExtraLifeCounter = 0;
    m_CameraX = 0;
    m_PreviousCameraX = 0;
    m_GroundLevel = 11;
    m_GenerationColumn = 0;
    m_GenerationDifficulty = 0;
    m_TimeRemaining = InitialTimeSeconds;
    m_TimerFrame = 0;
    m_NextBossDistance = BossDistance;
    m_BossActive = 0;
    m_BossIndex = -1;
    m_BossSpawnTimer = 0;

    memset(m_Enemies, 0, sizeof(m_Enemies));
    memset(m_CoinsPool, 0, sizeof(m_CoinsPool));
    memset(m_Fireballs, 0, sizeof(m_Fireballs));
    memset(m_Particles, 0, sizeof(m_Particles));

    GenerateInitialTerrain();
    ResetPlayer();
    EmitSound(SoundStart);
}

void MarioGameplay::StartGame()
{
    ResetGame();
    m_State = StatePlaying;
}

void MarioGameplay::StartAttract()
{
    ResetGame();
    m_State = StateAttract;
    m_AttractTimer = 0;
    m_AttractStartX = m_Player.X;
}

void MarioGameplay::Update(const GameInput& input)
{
    ++m_Tick;
    UpdateStars();

    if (m_State == StateTitle)
    {
        UpdateTitle(input);
        return;
    }

    if (m_State == StateAttract)
    {
        UpdateAttract(input);
        return;
    }

    if (m_State == StateGameOver)
    {
        UpdateGameOver(input);
        return;
    }

    UpdatePlaying(input);
}

void MarioGameplay::UpdateTitle(const GameInput& input)
{
    if (input.Start || input.Fire || input.Jump)
    {
        StartGame();
        return;
    }

    if (++m_AttractTimer >= 900)
        StartAttract();
}

void MarioGameplay::UpdateAttract(const GameInput& input)
{
    if (input.Start || input.Fire || input.Jump)
    {
        StartGame();
        return;
    }

    ++m_AttractTimer;

    GameInput demo;
    demo.Right = true;
    demo.Jump = (m_AttractTimer % 90) < 8;
    demo.Fire = true;

    UpdatePlayer(demo);
    UpdateEnemies();
    UpdateCoins();
    UpdateFireballs();
    UpdateParticles();
    UpdateCamera();
    GenerateTerrainAhead();
    CheckPlayerCollisions();
    CheckEnemyCollisions();
    CheckFireballCollisions();

    if (m_AttractTimer >= 600)
    {
        m_State = StateTitle;
        m_AttractTimer = 0;
    }
}

void MarioGameplay::UpdateGameOver(const GameInput& input)
{
    if (m_GameOverTimer > 0)
        --m_GameOverTimer;

    if (input.Start || input.Fire || m_GameOverTimer == 0)
    {
        m_State = StateTitle;
        m_AttractTimer = 0;
    }
}

void MarioGameplay::UpdatePlaying(const GameInput& input)
{
    if (m_DeathTimer > 0)
    {
        --m_DeathTimer;

        if (m_DeathTimer == 0)
        {
            if (m_Lives <= 0)
            {
                m_State = StateGameOver;
                m_GameOverTimer = 300;

                if (m_Score > m_HighScore)
                    m_HighScore = m_Score;

                EmitSound(SoundGameOver);
                return;
            }

            ResetPlayer();
            m_Player.X = m_CameraX * FixedOne + PlayerStartX * FixedOne;
        }

        UpdateCountdown();
        return;
    }

    UpdateCountdown();

    if (m_State != StatePlaying)
        return;

    UpdatePlayer(input);
    UpdateEnemies();
    UpdateCoins();
    UpdateFireballs();
    UpdateParticles();
    UpdateCamera();
    GenerateTerrainAhead();

    CheckPlayerCollisions();
    CheckEnemyCollisions();
    CheckFireballCollisions();

    if (m_Player.Y > (ScreenHeight + 48) * FixedOne)
        KillPlayer();

    if (m_BossActive && m_BossSpawnTimer > 0)
        --m_BossSpawnTimer;
}

// -----------------------------------------------------------------------------
// Player movement
// -----------------------------------------------------------------------------

void MarioGameplay::UpdatePlayer(const GameInput& input)
{
    if (!m_Player.Alive)
        return;

    const int HalfPixel = FixedOne / 2;
    const int TileFixed = TileSize * FixedOne;

    // ---------------------------------------------------------
    // Horizontal acceleration and friction
    // ---------------------------------------------------------

    int direction = 0;

    if (input.Left)
        --direction;

    if (input.Right)
        ++direction;

    if (direction != 0)
    {
        int acceleration = m_Player.OnGround
            ? PlayerAcceleration
            : PlayerAirAcceleration;

        m_Player.VelocityX = MoveTowards(
            m_Player.VelocityX,
            direction * PlayerMaxSpeed,
            acceleration);

        m_Player.FacingRight = direction > 0;
    }
    else
    {
        int friction = m_Player.OnGround
            ? PlayerFriction
            : PlayerAirAcceleration / 2;

        m_Player.VelocityX = MoveTowards(
            m_Player.VelocityX, 0, friction);
    }

    // ---------------------------------------------------------
    // Horizontal collision, resolved independently
    // ---------------------------------------------------------

    int remainingX = m_Player.VelocityX;

    while (remainingX != 0)
    {
        int step = Clamp(remainingX, -HalfPixel, HalfPixel);
        remainingX -= step;

        int candidateX = m_Player.X + step;

        int left = FloorDiv(
            candidateX + PlayerCollisionInsetX * FixedOne,
            FixedOne);

        int right = FloorDiv(
            candidateX +
            (PlayerCollisionInsetX + m_Player.Width) * FixedOne - 1,
            FixedOne);

        int top = FloorDiv(m_Player.Y, FixedOne);

        int bottom = FloorDiv(
            m_Player.Y + m_Player.Height * FixedOne - 1,
            FixedOne);

        int firstColumn = FloorDiv(left, TileSize);
        int lastColumn = FloorDiv(right, TileSize);
        int firstRow = FloorDiv(top, TileSize);
        int lastRow = FloorDiv(bottom, TileSize);

        bool collided = false;

        for (int column = firstColumn;
             column <= lastColumn && !collided; ++column)
        {
            for (int row = firstRow; row <= lastRow; ++row)
            {
                int tile = GetTile(column, row);

                // Platforms do not block horizontal movement.
                if (!IsSolidTile(tile) || tile == TilePlatform)
                    continue;

                if (step > 0)
                {
                    m_Player.X =
                        (column * TileSize -
                         PlayerCollisionInsetX -
                         m_Player.Width) * FixedOne;
                }
                else
                {
                    m_Player.X =
                        ((column + 1) * TileSize -
                         PlayerCollisionInsetX) * FixedOne;
                }

                m_Player.VelocityX = 0;
                remainingX = 0;
                collided = true;
                break;
            }
        }

        if (!collided)
            m_Player.X = candidateX;
    }

    // ---------------------------------------------------------
    // Jump input buffering and coyote time
    // ---------------------------------------------------------

    bool jumpPressed = input.Jump && !m_Player.JumpWasDown;
    m_Player.JumpWasDown = input.Jump;

    if (jumpPressed)
        m_Player.JumpBufferTimer = JumpBufferFrames;
    else if (m_Player.JumpBufferTimer > 0)
        --m_Player.JumpBufferTimer;

    if (m_Player.OnGround)
        m_Player.CoyoteTimer = CoyoteFrames;
    else if (m_Player.CoyoteTimer > 0)
        --m_Player.CoyoteTimer;

    if (m_Player.JumpBufferTimer > 0 &&
        (m_Player.OnGround || m_Player.CoyoteTimer > 0))
    {
        m_Player.VelocityY = PlayerJumpVelocity;
        m_Player.OnGround = false;
        m_Player.JumpBufferTimer = 0;
        m_Player.CoyoteTimer = 0;

        EmitSound(SoundJump);
    }

    // Releasing jump cuts the upward velocity, allowing shorter jumps.
    if (!input.Jump &&
        m_Player.VelocityY < PlayerJumpVelocity / 2)
    {
        m_Player.VelocityY = PlayerJumpVelocity / 2;
    }

    // ---------------------------------------------------------
    // Gravity
    // ---------------------------------------------------------

    m_Player.VelocityY += Gravity;

    if (m_Player.VelocityY > MaximumFallSpeed)
        m_Player.VelocityY = MaximumFallSpeed;

    // ---------------------------------------------------------
    // Vertical collision, resolved independently
    // ---------------------------------------------------------

    m_Player.OnGround = false;

    int remainingY = m_Player.VelocityY;

    while (remainingY != 0)
    {
        int step = Clamp(remainingY, -HalfPixel, HalfPixel);
        remainingY -= step;

        int oldBottom = m_Player.Y + m_Player.Height * FixedOne;
        int candidateY = m_Player.Y + step;
        int newBottom = candidateY + m_Player.Height * FixedOne;

        int left = FloorDiv(
            m_Player.X + PlayerCollisionInsetX * FixedOne,
            FixedOne);

        int right = FloorDiv(
            m_Player.X +
            (PlayerCollisionInsetX + m_Player.Width) * FixedOne - 1,
            FixedOne);

        int firstColumn = FloorDiv(left, TileSize);
        int lastColumn = FloorDiv(right, TileSize);

        int top = FloorDiv(candidateY, FixedOne);
        int bottom = FloorDiv(newBottom - 1, FixedOne);

        int firstRow = FloorDiv(top, TileSize);
        int lastRow = FloorDiv(bottom, TileSize);

        bool collided = false;

        if (step > 0)
        {
            // Falling: solid blocks and one-way platform tops.
            for (int column = firstColumn;
                 column <= lastColumn && !collided; ++column)
            {
                for (int row = firstRow; row <= lastRow; ++row)
                {
                    int tile = GetTile(column, row);

                    if (!IsSolidTile(tile) || tile == TilePlatform)
                        continue;

                    m_Player.Y =
                        (row * TileSize - m_Player.Height) * FixedOne;

                    m_Player.VelocityY = 0;
                    m_Player.OnGround = true;
                    collided = true;
                    break;
                }
            }

            // One-way platforms only catch Mario while descending
            // through their top surface.
            if (!collided)
            {
                int firstPlatformRow = FloorDiv(oldBottom, TileFixed);
                int lastPlatformRow = FloorDiv(newBottom, TileFixed);

                for (int row = firstPlatformRow;
                     row <= lastPlatformRow && !collided; ++row)
                {
                    int platformTop = row * TileFixed;

                    if (oldBottom > platformTop ||
                        newBottom < platformTop)
                        continue;

                    for (int column = firstColumn;
                         column <= lastColumn; ++column)
                    {
                        if (GetTile(column, row) != TilePlatform)
                            continue;

                        int platformLeft = column * TileFixed;
                        int platformRight = platformLeft + TileFixed;

                        int playerLeft =
                            m_Player.X +
                            PlayerCollisionInsetX * FixedOne;

                        int playerRight =
                            playerLeft + m_Player.Width * FixedOne;

                        if (playerRight <= platformLeft ||
                            playerLeft >= platformRight)
                            continue;

                        m_Player.Y =
                            (row * TileSize - m_Player.Height) * FixedOne;

                        m_Player.VelocityY = 0;
                        m_Player.OnGround = true;
                        collided = true;
                        break;
                    }
                }
            }
        }
        else
        {
            // Rising: only full solid blocks stop Mario.
            for (int column = firstColumn;
                 column <= lastColumn && !collided; ++column)
            {
                for (int row = firstRow; row <= lastRow; ++row)
                {
                    int tile = GetTile(column, row);

                    if (!IsSolidTile(tile) || tile == TilePlatform)
                        continue;

                    m_Player.Y =
                        ((row + 1) * TileSize) * FixedOne;

                    m_Player.VelocityY = 0;
                    collided = true;
                    break;
                }
            }
        }

        if (collided)
        {
            remainingY = 0;
            break;
        }

        m_Player.Y = candidateY;
    }

    if (m_Player.OnGround)
        m_Player.CoyoteTimer = CoyoteFrames;

    // ---------------------------------------------------------
    // Fireballs
    // ---------------------------------------------------------

    if (m_Player.FireTimer > 0)
        --m_Player.FireTimer;

    if (input.Fire && m_Player.FireTimer == 0)
    {
        SpawnFireball();
        m_Player.FireTimer = 12;
    }

    // ---------------------------------------------------------
    // Animation
    // ---------------------------------------------------------

    ++m_Player.AnimationTimer;

    if (m_Player.AnimationTimer >= 8)
    {
        m_Player.AnimationTimer = 0;
        m_Player.Frame = (m_Player.Frame + 1) & 3;
    }
}

// -----------------------------------------------------------------------------
// Countdown and boss encounters
// -----------------------------------------------------------------------------

void MarioGameplay::UpdateCountdown()
{
    if (m_TimeRemaining <= 0)
        return;

    ++m_TimerFrame;

    if (m_TimerFrame >= 60)
    {
        m_TimerFrame = 0;
        --m_TimeRemaining;

        if (m_TimeRemaining <= 0)
        {
            m_TimeRemaining = 0;
            KillPlayer();
        }
    }
}

void MarioGameplay::SpawnBoss()
{
    if (m_BossActive)
        return;

    int spawnX = m_Player.X / FixedOne + ScreenWidth + 40;
    int spawnY = 72;

    SpawnEnemy(EnemyBoss, spawnX, spawnY);

    for (int i = 0; i < MaxEnemies; ++i)
    {
        if (m_Enemies[i].Alive && m_Enemies[i].Type == EnemyBoss)
        {
            m_BossIndex = i;
            m_BossActive = 1;
            m_BossSpawnTimer = 120;
            break;
        }
    }
}

void MarioGameplay::DefeatBoss(int index)
{
    if (index < 0 || index >= MaxEnemies)
        return;

    Enemy& boss = m_Enemies[index];

    if (!boss.Alive || boss.Type != EnemyBoss)
        return;

    boss.Alive = false;
    m_BossActive = 0;
    m_BossIndex = -1;

    ++m_GenerationDifficulty;

    m_Score += 5000;
    m_TimeRemaining = InitialTimeSeconds;
    m_TimerFrame = 0;
    m_NextBossDistance += BossDistance;

    // Clear any remaining boss projectiles.
    for (int i = 0; i < MaxFireballs; ++i)
    {
        if (m_Fireballs[i].Alive && m_Fireballs[i].Frame < 0)
            m_Fireballs[i].Alive = false;
    }

    for (int i = 0; i < 12; ++i)
    {
        int vx = RandomRange(-3, 3) * FixedOne / 2;
        int vy = RandomRange(-4, 1) * FixedOne / 2;
        SpawnParticle(boss.X, boss.Y, vx, vy, 14);
    }

    EmitSound(SoundEnemyKilled);
}

// -----------------------------------------------------------------------------
// Enemies
// -----------------------------------------------------------------------------

void MarioGameplay::SpawnEnemy(int type, int x, int y)
{
    for (int i = 0; i < MaxEnemies; ++i)
    {
        Enemy& enemy = m_Enemies[i];

        if (enemy.Alive)
            continue;

        memset(&enemy, 0, sizeof(enemy));

        enemy.Type = type;
        enemy.X = x * FixedOne;
        enemy.Y = y * FixedOne;
        enemy.Width = type == EnemyBoss ? 24 : 14;
        enemy.Height = type == EnemyBoss ? 24 : 14;
        enemy.VelocityX = type == EnemyBoss ? -FixedOne / 2 : -FixedOne / 2;
        enemy.HitPoints = type == EnemyBoss
            ? 8 + m_GenerationDifficulty * 4
            : 1;
        enemy.Alive = true;
        enemy.FacingRight = false;

        return;
    }
}

void MarioGameplay::UpdateEnemies()
{
    for (int i = 0; i < MaxEnemies; ++i)
    {
        Enemy& enemy = m_Enemies[i];

        if (!enemy.Alive)
            continue;

        ++enemy.AnimationTimer;

        if (enemy.AnimationTimer >= 10)
        {
            enemy.AnimationTimer = 0;
            enemy.Frame = (enemy.Frame + 1) & 1;
        }

        if (enemy.Type == EnemyBoss)
        {
            int playerX = m_Player.X / FixedOne + PlayerCollisionInsetX;
            int playerY = m_Player.Y / FixedOne;
            int enemyX = enemy.X / FixedOne;
            int enemyY = enemy.Y / FixedOne;

            // Approach Mario, then maintain some distance.
            if (enemyX > playerX + 90)
                enemy.X += enemy.VelocityX;
            else if (enemyX < playerX + 125)
                enemy.X -= enemy.VelocityX / 3;

            if (enemyY < playerY - 8)
                enemy.Y += FixedOne / 2;
            else if (enemyY > playerY + 8)
                enemy.Y -= FixedOne / 2;

            enemy.Y = Clamp(enemy.Y, 28 * FixedOne, 130 * FixedOne);

            // Fire more frequently as boss difficulty increases.
            int fireInterval = 55 - m_GenerationDifficulty * 5;

            if (fireInterval < 18)
                fireInterval = 18;

            if (m_Tick % fireInterval == 0 && m_Player.Alive)
            {
                for (int shot = 0; shot < MaxFireballs; ++shot)
                {
                    Fireball& fireball = m_Fireballs[shot];

                    if (fireball.Alive)
                        continue;

                    int bossCenterX = enemy.X + enemy.Width * FixedOne / 2;
                    int bossCenterY = enemy.Y + enemy.Height * FixedOne / 2;
                    int playerCenterX = m_Player.X + m_Player.Width * FixedOne / 2;
                    int playerCenterY = m_Player.Y + m_Player.Height * FixedOne / 2;

                    fireball.X = bossCenterX;
                    fireball.Y = bossCenterY;

                    fireball.VelocityX = playerCenterX >= bossCenterX
                        ? FixedOne * 2
                        : -FixedOne * 2;

                    int verticalDifference = playerCenterY - bossCenterY;
                    fireball.VelocityY = Clamp(verticalDifference / 35,
                                                -FixedOne,
                                                FixedOne);

                    // Negative Frame identifies a boss projectile.
                    fireball.Frame = -1;
                    fireball.Alive = true;
                    break;
                }
            }

            // Spawn regular enemies near the active boss.
            if (m_BossSpawnTimer <= 0)
            {
                int groundY = m_GroundLevel * TileSize - 14;
                int spawnX = enemyX + RandomRange(-48, 48);

                if (spawnX < m_CameraX + 24)
                    spawnX = m_CameraX + 24;

                int type = Random(2) == 0 ? EnemyGoomba : EnemyKoopa;
                SpawnEnemy(type, spawnX, groundY);

                m_BossSpawnTimer = 180 - m_GenerationDifficulty * 10;

                if (m_BossSpawnTimer < 70)
                    m_BossSpawnTimer = 70;
            }
        }
        else
        {
            enemy.X += enemy.VelocityX;

            int x = enemy.X / FixedOne;
            int y = enemy.Y / FixedOne;
            int frontX = enemy.VelocityX < 0 ? x : x + enemy.Width;
            int footY = y + enemy.Height;

            if (!IsSolidTile(GetTile(FloorDiv(frontX, TileSize),
                                     FloorDiv(footY, TileSize))))
            {
                enemy.VelocityX = -enemy.VelocityX;
            }

            int frontTile = FloorDiv(frontX, TileSize);
            int topTile = FloorDiv(y + enemy.Height - 2, TileSize);

            if (IsSolidTile(GetTile(frontTile, topTile)))
                enemy.VelocityX = -enemy.VelocityX;

            if (enemy.X < (m_CameraX - 80) * FixedOne)
                enemy.Alive = false;
        }
    }
}

// -----------------------------------------------------------------------------
// Coins, projectiles and particles
// -----------------------------------------------------------------------------

void MarioGameplay::SpawnCoin(int x, int y)
{
    for (int i = 0; i < MaxCoins; ++i)
    {
        Coin& coin = m_CoinsPool[i];

        if (coin.Alive)
            continue;

        coin.X = x * FixedOne;
        coin.Y = y * FixedOne;
        coin.Frame = 0;
        coin.AnimationTimer = 0;
        coin.Alive = true;
        return;
    }
}

void MarioGameplay::UpdateCoins()
{
    for (int i = 0; i < MaxCoins; ++i)
    {
        Coin& coin = m_CoinsPool[i];

        if (!coin.Alive)
            continue;

        if (++coin.AnimationTimer >= 8)
        {
            coin.AnimationTimer = 0;
            coin.Frame = (coin.Frame + 1) & 3;
        }

        int dx = (coin.X - m_Player.X) / FixedOne;
        int dy = (coin.Y - m_Player.Y) / FixedOne;

        if (dx >= -16 && dx <= 16 && dy >= -20 && dy <= 20)
            CollectCoin(i);

        if (coin.X < (m_CameraX - 32) * FixedOne)
            coin.Alive = false;
    }
}

void MarioGameplay::CollectCoin(int index)
{
    if (index < 0 || index >= MaxCoins)
        return;

    Coin& coin = m_CoinsPool[index];

    if (!coin.Alive)
        return;

    coin.Alive = false;
    ++m_Coins;
    ++m_ExtraLifeCounter;
    m_Score += 100;

    EmitSound(SoundCoin);

    if (m_ExtraLifeCounter >= CoinsPerLife)
    {
        m_ExtraLifeCounter -= CoinsPerLife;
        AwardExtraLife();
    }
}

void MarioGameplay::AwardExtraLife()
{
    if (m_Lives < MaxLives)
        ++m_Lives;

    EmitSound(SoundExtraLife);
}

void MarioGameplay::SpawnFireball()
{
    for (int i = 0; i < MaxFireballs; ++i)
    {
        Fireball& fireball = m_Fireballs[i];

        if (fireball.Alive)
            continue;

        fireball.X = m_Player.X + (m_Player.FacingRight ? 14 : 2) * FixedOne;
        fireball.Y = m_Player.Y + 7 * FixedOne;
        fireball.VelocityX = m_Player.FacingRight
            ? FireballSpeed : -FireballSpeed;
        fireball.VelocityY = -FixedOne / 2;
        fireball.Frame = 0;
        fireball.Alive = true;

        EmitSound(SoundFireball);
        return;
    }
}

void MarioGameplay::UpdateFireballs()
{
    for (int i = 0; i < MaxFireballs; ++i)
    {
        Fireball& fireball = m_Fireballs[i];

        if (!fireball.Alive)
            continue;

        fireball.X += fireball.VelocityX;
        fireball.Y += fireball.VelocityY;

        int x = fireball.X / FixedOne;
        int y = fireball.Y / FixedOne;

        if (fireball.Frame < 0)
        {
            // Boss projectile: remove it if it hits terrain.
            if (IsSolidTile(GetTile(FloorDiv(x, TileSize),
                                    FloorDiv(y, TileSize))))
            {
                fireball.Alive = false;
                continue;
            }
        }
        else
        {
            fireball.VelocityY += Gravity / 2;

            if (fireball.VelocityY > FixedOne * 2)
                fireball.VelocityY = FixedOne * 2;

            ++fireball.Frame;

            if (IsSolidTile(GetTile(FloorDiv(x, TileSize),
                                    FloorDiv(y, TileSize))))
            {
                fireball.Alive = false;
                SpawnParticle(fireball.X, fireball.Y, 0, -FixedOne, 14);
            }
        }

        if (x < m_CameraX - 16 || x > m_CameraX + ScreenWidth + 32 ||
            y < -32 || y > ScreenHeight + 32)
        {
            fireball.Alive = false;
        }
    }
}

void MarioGameplay::SpawnParticle(int x, int y, int velocityX,
                                  int velocityY, uint8_t color)
{
    for (int i = 0; i < MaxParticles; ++i)
    {
        Particle& particle = m_Particles[i];

        if (particle.Alive)
            continue;

        particle.X = x;
        particle.Y = y;
        particle.VelocityX = velocityX;
        particle.VelocityY = velocityY;
        particle.Life = 24;
        particle.Color = color;
        particle.Alive = true;
        return;
    }
}

void MarioGameplay::UpdateParticles()
{
    for (int i = 0; i < MaxParticles; ++i)
    {
        Particle& particle = m_Particles[i];

        if (!particle.Alive)
            continue;

        particle.X += particle.VelocityX;
        particle.Y += particle.VelocityY;
        particle.VelocityY += FixedOne / 12;

        if (--particle.Life <= 0)
            particle.Alive = false;
    }
}

// -----------------------------------------------------------------------------
// Terrain generation
// -----------------------------------------------------------------------------

void MarioGameplay::GenerateInitialTerrain()
{
    memset(m_Terrain, 0, sizeof(m_Terrain));

    m_GroundLevel = 11;
    m_GenerationColumn = 0;

    for (int column = 0; column < MapColumns; ++column)
        GenerateColumn(column);

    for (int column = 8; column < MapColumns; ++column)
        GenerateObjects(column);

    m_GenerationColumn = MapColumns;
}

void MarioGameplay::GenerateTerrainAhead()
{
    int playerColumn = FloorDiv(m_Player.X / FixedOne, TileSize);
    int targetColumn = playerColumn + MapColumns / 2;

    while (m_GenerationColumn <= targetColumn)
    {
        GenerateColumn(m_GenerationColumn);
        GenerateObjects(m_GenerationColumn);
        ++m_GenerationColumn;
    }

    int distance = m_Player.X / FixedOne;

    if (!m_BossActive && distance >= m_NextBossDistance)
        SpawnBoss();

    m_Distance = distance;
}

void MarioGameplay::GenerateColumn(int worldColumn)
{
    const int PitDeathTile = 255;
    int index = worldColumn % MapColumns;

    if (index < 0)
        index += MapColumns;

    TerrainColumn& column = m_Terrain[index];

    column.WorldColumn = worldColumn;
    memset(column.Tiles, 0, sizeof(column.Tiles));

    if (worldColumn < 10)
    {
        for (int row = m_GroundLevel; row < MapRows; ++row)
            column.Tiles[row] = TileGround;

        return;
    }

    if (Random(100) < 3 && m_GroundLevel < 11)
        ++m_GroundLevel;
    else if (Random(100) < 3 && m_GroundLevel > 9)
        --m_GroundLevel;

    bool hole = false;

    // Create occasional pits with a lethal floor tile.
    if (worldColumn > 20 && Random(100) < 7)
    {
        int holeLength = RandomRange(2, 4);

        if ((worldColumn % 7) < holeLength)
            hole = true;
    }

    if (hole)
    {
        column.Tiles[MapRows - 1] = static_cast<uint8_t>(PitDeathTile);
    }
    else
    {
        for (int row = m_GroundLevel; row < MapRows; ++row)
            column.Tiles[row] = TileGround;
    }

    if (worldColumn > 15 && !hole && Random(100) < 5)
    {
        int platformRow = m_GroundLevel - RandomRange(3, 5);

        if (platformRow >= 2)
            column.Tiles[platformRow] = TilePlatform;
    }

    if (worldColumn > 20 && !hole && Random(100) < 4)
    {
        int brickRow = m_GroundLevel - 3;

        if (brickRow >= 2)
            column.Tiles[brickRow] = TileBrick;
    }

    if (worldColumn > 20 && !hole && Random(100) < 3)
    {
        int questionRow = m_GroundLevel - 3;

        if (questionRow >= 2)
            column.Tiles[questionRow] = TileQuestion;
    }
}

void MarioGameplay::GenerateObjects(int worldColumn)
{
    const int PitDeathTile = 255;

    int index = worldColumn % MapColumns;

    if (index < 0)
        index += MapColumns;

    TerrainColumn& column = m_Terrain[index];

    if (column.WorldColumn != worldColumn)
        return;

    if (column.Tiles[MapRows - 1] == PitDeathTile)
        return;

    // Find this column's actual ground height.
    int groundRow = -1;

    for (int row = 0; row < MapRows; ++row)
    {
        if (column.Tiles[row] == TileGround)
        {
            groundRow = row;
            break;
        }
    }

    if (groundRow < 0)
        return;

    int groundY = groundRow * TileSize;

    if (worldColumn > 15 && Random(100) < 10)
    {
        int count = RandomRange(1, 3);

        for (int i = 0; i < count; ++i)
        {
            SpawnCoin(
                worldColumn * TileSize,
                groundY - 28 - i * 18);
        }
    }

    if (worldColumn > 20 && Random(100) < 8)
    {
        int type = Random(2) == 0 ? EnemyGoomba : EnemyKoopa;

        SpawnEnemy(
            type,
            worldColumn * TileSize + 1,
            groundY - 14);
    }
}

int MarioGameplay::GetTile(int worldColumn, int row) const
{
    if (row < 0)
        return TileEmpty;

    if (row >= MapRows)
        return TileGround;

    int index = worldColumn % MapColumns;

    if (index < 0)
        index += MapColumns;

    const TerrainColumn& column = m_Terrain[index];

    if (column.WorldColumn != worldColumn)
        return TileEmpty;

    return column.Tiles[row];
}

void MarioGameplay::SetTile(int worldColumn, int row, int tile)
{
    if (row < 0 || row >= MapRows)
        return;

    int index = worldColumn % MapColumns;

    if (index < 0)
        index += MapColumns;

    TerrainColumn& column = m_Terrain[index];

    if (column.WorldColumn == worldColumn)
        column.Tiles[row] = static_cast<uint8_t>(tile);
}

bool MarioGameplay::IsSolidTile(int tile) const
{
    return tile == TileGround || tile == TileBrick ||
           tile == TileQuestion || tile == TileUsedQuestion ||
           tile == TilePipeTopLeft || tile == TilePipeTopRight ||
           tile == TilePipeLeft || tile == TilePipeRight ||
           tile == TilePlatform;
}

bool MarioGameplay::IsPlayerOnSolid(int worldX, int worldY) const
{
    return IsSolidTile(GetTile(FloorDiv(worldX, TileSize),
                               FloorDiv(worldY, TileSize)));
}

// -----------------------------------------------------------------------------
// Collision handling
// -----------------------------------------------------------------------------

void MarioGameplay::CheckPlayerCollisions()
{
    if (!m_Player.Alive)
        return;

    const int PitDeathTile = 255;

    int playerX = m_Player.X / FixedOne + PlayerCollisionInsetX;
    int playerY = m_Player.Y / FixedOne;

    int left = playerX;
    int right = playerX + m_Player.Width - 1;
    int top = playerY;
    int bottom = playerY + m_Player.Height - 1;

    // Check terrain hazards overlapped by the player.
    int firstColumn = FloorDiv(left, TileSize);
    int lastColumn = FloorDiv(right, TileSize);
    int firstRow = FloorDiv(top, TileSize);
    int lastRow = FloorDiv(bottom, TileSize);

    for (int column = firstColumn; column <= lastColumn; ++column)
    {
        for (int row = firstRow; row <= lastRow; ++row)
        {
            if (GetTile(column, row) == PitDeathTile)
            {
                KillPlayer();
                return;
            }
        }
    }

    // Collect coins.
    for (int i = 0; i < MaxCoins; ++i)
    {
        Coin& coin = m_CoinsPool[i];

        if (!coin.Alive)
            continue;

        int cx = coin.X / FixedOne;
        int cy = coin.Y / FixedOne;

        if (right >= cx - 6 && left <= cx + 6 &&
            bottom >= cy - 8 && top <= cy + 8)
        {
            CollectCoin(i);
        }
    }

    // Boss projectiles are marked with a negative Frame value.
    for (int i = 0; i < MaxFireballs; ++i)
    {
        Fireball& fireball = m_Fireballs[i];

        if (!fireball.Alive || fireball.Frame >= 0)
            continue;

        int fx = fireball.X / FixedOne;
        int fy = fireball.Y / FixedOne;

        if (right >= fx - 4 && left <= fx + 4 &&
            bottom >= fy - 4 && top <= fy + 4)
        {
            fireball.Alive = false;
            KillPlayer();
            return;
        }
    }

    CheckEnemyCollisions();
}

void MarioGameplay::CheckEnemyCollisions()
{
    if (!m_Player.Alive)
        return;

    int px = m_Player.X / FixedOne;
    int py = m_Player.Y / FixedOne;
    int pr = px + m_Player.Width - 1;
    int pb = py + m_Player.Height - 1;

    for (int i = 0; i < MaxEnemies; ++i)
    {
        Enemy& enemy = m_Enemies[i];

        if (!enemy.Alive)
            continue;

        int ex = enemy.X / FixedOne;
        int ey = enemy.Y / FixedOne;
        int er = ex + enemy.Width - 1;
        int eb = ey + enemy.Height - 1;

        if (pr >= ex && px <= er && pb >= ey && py <= eb)
        {
            KillPlayer();
            return;
        }
    }
}

void MarioGameplay::CheckFireballCollisions()
{
    for (int f = 0; f < MaxFireballs; ++f)
    {
        Fireball& fireball = m_Fireballs[f];

        if (!fireball.Alive || fireball.Frame < 0)
            continue;

        int fx = fireball.X / FixedOne;
        int fy = fireball.Y / FixedOne;

        for (int e = 0; e < MaxEnemies; ++e)
        {
            Enemy& enemy = m_Enemies[e];

            if (!enemy.Alive)
                continue;

            int ex = enemy.X / FixedOne;
            int ey = enemy.Y / FixedOne;

            if (fx < ex - 5 || fx > ex + enemy.Width + 5 ||
                fy < ey - 5 || fy > ey + enemy.Height + 5)
                continue;

            fireball.Alive = false;
            --enemy.HitPoints;

            if (enemy.HitPoints <= 0)
            {
                if (enemy.Type == EnemyBoss)
                {
                    DefeatBoss(e);
                }
                else
                {
                    enemy.Alive = false;
                    m_Score += enemy.Type == EnemyKoopa ? 300 : 200;
                    EmitSound(SoundEnemyKilled);

                    for (int p = 0; p < 4; ++p)
                    {
                        SpawnParticle(enemy.X, enemy.Y,
                                      RandomRange(-2, 2) * FixedOne / 2,
                                      RandomRange(-3, 0) * FixedOne / 2,
                                      14);
                    }
                }
            }

            break;
        }
    }
}

void MarioGameplay::KillPlayer()
{
    if (!m_Player.Alive || m_DeathTimer > 0)
        return;

    m_Player.Alive = false;
    --m_Lives;
    m_DeathTimer = 60;

    memset(m_Fireballs, 0, sizeof(m_Fireballs));

    EmitSound(SoundPlayerHit);

    if (m_Lives < 0)
        m_Lives = 0;
}

// -----------------------------------------------------------------------------
// Camera and stars
// -----------------------------------------------------------------------------

void MarioGameplay::UpdateCamera()
{
    m_PreviousCameraX = m_CameraX;

    int playerScreenX = m_Player.X / FixedOne - m_CameraX;

    if (playerScreenX > 120)
        m_CameraX = m_Player.X / FixedOne - 120;

    if (playerScreenX < 64 && m_CameraX > 0)
        m_CameraX = m_Player.X / FixedOne - 64;

    if (m_CameraX < 0)
        m_CameraX = 0;

    m_BackgroundOffset = (m_CameraX / 3) % ScreenWidth;
    m_CloudOffset = (m_CameraX / 5) % ScreenWidth;
}

void MarioGameplay::UpdateStars()
{
    for (int i = 0; i < MaxStars; ++i)
    {
        Star& star = m_Stars[i];

        star.X -= star.Speed;

        if (star.X < 0)
        {
            star.X = ScreenWidth - 1;
            star.Y = (star.Y * 37 + i * 19 + 11) % ScreenHeight;
        }
    }
}

int MarioGameplay::WorldToScreenX(int worldX) const
{
    return worldX - m_CameraX;
}

// -----------------------------------------------------------------------------
// Drawing primitives
// -----------------------------------------------------------------------------

void MarioGameplay::Clear(uint8_t color)
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth)
        return;

    for (int y = 0; y < ScreenHeight; ++y)
        memset(m_FrameBuffer + y * m_Pitch, color, ScreenWidth);
}

void MarioGameplay::Pixel(int x, int y, uint8_t color)
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth)
        return;

    if (x < 0 || x >= ScreenWidth || y < 0 || y >= ScreenHeight)
        return;

    m_FrameBuffer[y * m_Pitch + x] = color;
}

void MarioGameplay::Rectangle(int x, int y, int width, int height, uint8_t color)
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth || width <= 0 || height <= 0)
        return;

    if (x < 0)
    {
        width += x;
        x = 0;
    }

    if (y < 0)
    {
        height += y;
        y = 0;
    }

    if (x >= ScreenWidth || y >= ScreenHeight)
        return;

    if (width > ScreenWidth - x)
        width = ScreenWidth - x;

    if (height > ScreenHeight - y)
        height = ScreenHeight - y;

    if (width <= 0 || height <= 0)
        return;

    for (int row = 0; row < height; ++row)
        memset(m_FrameBuffer + (y + row) * m_Pitch + x, color, width);
}

void MarioGameplay::Sprite(int x, int y, const uint16_t* data,
                           int width, int height, uint8_t transparent)
{
    if (!data || width <= 0 || height <= 0)
        return;

    for (int sy = 0; sy < height; ++sy)
    {
        for (int sx = 0; sx < width; ++sx)
        {
            uint16_t color = data[sy * width + sx];

            if (color != transparent)
                Pixel(x + sx, y + sy, static_cast<uint8_t>(color));
        }
    }
}

// -----------------------------------------------------------------------------
// Text rendering
// -----------------------------------------------------------------------------

static uint8_t GetGlyphRow(char c, int row)
{
    static const uint8_t digits[10][5] =
    {
        {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7},
        {5,5,7,1,1}, {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1},
        {7,5,7,5,7}, {7,5,7,1,7}
    };

    static const uint8_t letters[26][5] =
    {
        {2,5,7,5,5}, {6,5,6,5,6}, {3,4,4,4,3}, {6,5,5,5,6},
        {7,4,6,4,7}, {7,4,6,4,4}, {3,4,5,5,3}, {5,5,7,5,5},
        {7,2,2,2,7}, {1,1,1,5,2}, {5,5,6,5,5}, {4,4,4,4,7},
        {5,7,7,5,5}, {5,7,7,7,5}, {2,5,5,5,2}, {6,5,6,4,4},
        {2,5,5,7,3}, {6,5,6,5,5}, {3,4,2,1,6}, {7,2,2,2,2},
        {5,5,5,5,7}, {5,5,5,5,2}, {5,5,7,7,5}, {5,5,2,5,5},
        {5,5,2,2,2}, {7,1,2,4,7}
    };

    if (row < 0 || row >= 5)
        return 0;

    if (c >= '0' && c <= '9')
        return digits[c - '0'][row];

    if (c >= 'A' && c <= 'Z')
        return letters[c - 'A'][row];

    if (c >= 'a' && c <= 'z')
        return letters[c - 'a'][row];

    if (c == '-')
        return row == 2 ? 7 : 0;

    if (c == ':')
        return row == 1 || row == 3 ? 2 : 0;

    if (c == '.')
        return row == 4 ? 2 : 0;

    if (c == '!')
        return row < 4 ? 2 : 0;

    return 0;
}

void MarioGameplay::Text(int x, int y, const char* text,
                         uint8_t color, int scale)
{
    if (!text || scale <= 0)
        return;

    while (*text)
    {
        char c = *text++;

        for (int row = 0; row < 5; ++row)
        {
            uint8_t bits = GetGlyphRow(c, row);

            for (int col = 0; col < 3; ++col)
            {
                if (bits & (4 >> col))
                    Rectangle(x + col * scale, y + row * scale,
                              scale, scale, color);
            }
        }

        x += 4 * scale;

        if (x >= ScreenWidth)
            break;
    }
}

// -----------------------------------------------------------------------------
// Scene drawing
// -----------------------------------------------------------------------------

void MarioGameplay::DrawBackground()
{
    Clear(9);

    Rectangle(0, 0, ScreenWidth, 82, 9);
    Rectangle(0, 82, ScreenWidth, 30, 1);

    // Distant hills.
    for (int i = 0; i < 6; ++i)
    {
        int x = ((i * 76) - (m_BackgroundOffset / 2)) % (ScreenWidth + 76);

        if (x < -40)
            x += ScreenWidth + 76;

        Rectangle(x, 104, 38, 24, 2);
        Rectangle(x + 8, 96, 22, 32, 2);
    }

    // Clouds.
    for (int i = 0; i < 4; ++i)
    {
        int x = ((i * 100 + 20) - m_CloudOffset) % (ScreenWidth + 50);

        if (x < -40)
            x += ScreenWidth + 50;

        Rectangle(x, 34 + (i % 2) * 17, 22, 7, 15);
        Rectangle(x + 5, 29 + (i % 2) * 17, 12, 7, 15);
        Rectangle(x + 18, 37 + (i % 2) * 17, 10, 4, 15);
    }

    for (int i = 0; i < MaxStars; ++i)
        Pixel(m_Stars[i].X, m_Stars[i].Y, m_Stars[i].Color);
}

void MarioGameplay::DrawTerrain()
{
    const int PitDeathTile = 255;

    int firstColumn = FloorDiv(m_CameraX, TileSize);
    int lastColumn = firstColumn + ScreenWidth / TileSize + 2;

    for (int worldColumn = firstColumn; worldColumn <= lastColumn; ++worldColumn)
    {
        int screenX = worldColumn * TileSize - m_CameraX;

        for (int row = 0; row < MapRows; ++row)
        {
            int tile = GetTile(worldColumn, row);

            if (tile == TileEmpty)
                continue;

            int y = row * TileSize;

            if (tile == PitDeathTile)
            {
                Rectangle(screenX, y, TileSize, TileSize, 4);
                Rectangle(screenX, y, TileSize, 3, 12);
                Rectangle(screenX + 2, y + 5, 4, 3, 14);
                Rectangle(screenX + 9, y + 10, 5, 3, 14);
            }
            else if (tile == TileGround)
            {
                Rectangle(screenX, y, TileSize, TileSize, 6);
                Rectangle(screenX, y, TileSize, 3, 10);
                Rectangle(screenX + 2, y + 6, 3, 2, 2);
                Rectangle(screenX + 10, y + 11, 4, 2, 2);
            }
            else if (tile == TileBrick)
            {
                Rectangle(screenX, y, TileSize, TileSize, 6);
                Rectangle(screenX, y, TileSize, 2, 14);
                Rectangle(screenX, y + 7, TileSize, 2, 14);
                Rectangle(screenX + 7, y, 2, 8, 14);
                Rectangle(screenX + 3, y + 9, 2, 7, 14);
            }
            else if (tile == TileQuestion)
            {
                Rectangle(screenX, y, TileSize, TileSize, 6);
                Rectangle(screenX + 2, y + 2, 12, 12, 14);
                Text(screenX + 5, y + 4, "?", 4);
            }
            else if (tile == TileUsedQuestion)
            {
                Rectangle(screenX, y, TileSize, TileSize, 6);
                Rectangle(screenX + 2, y + 2, 12, 12, 8);
            }
            else if (tile == TilePlatform)
            {
                Rectangle(screenX, y + 4, TileSize, 8, 6);
                Rectangle(screenX, y + 4, TileSize, 2, 14);
            }
            else
            {
                Rectangle(screenX, y, TileSize, TileSize, 2);
                Rectangle(screenX, y, TileSize, 3, 10);
            }
        }
    }
}

void MarioGameplay::DrawPlayer()
{
    if (!m_Player.Alive)
        return;

    int x = WorldToScreenX(m_Player.X / FixedOne);
    int y = m_Player.Y / FixedOne;

    if (m_Player.FacingRight)
    {
        Sprite(x, y, PlayerSpriteData, 16, 16, 0);
    }
    else
    {
        for (int sy = 0; sy < 16; ++sy)
        {
            for (int sx = 0; sx < 16; ++sx)
            {
                uint16_t color = PlayerSpriteData[sy * 16 + (15 - sx)];

                if (color != 0)
                    Pixel(x + sx, y + sy, static_cast<uint8_t>(color));
            }
        }
    }
}

void MarioGameplay::DrawEnemies()
{
    for (int i = 0; i < MaxEnemies; ++i)
    {
        const Enemy& enemy = m_Enemies[i];

        if (!enemy.Alive)
            continue;

        int x = WorldToScreenX(enemy.X / FixedOne);
        int y = enemy.Y / FixedOne;

        if (enemy.Type == EnemyBoss)
            Sprite(x, y, BossSpriteData, 24, 24, 0);
        else if (enemy.Type == EnemyKoopa)
            Sprite(x, y, KoopaSpriteData, 16, 16, 0);
        else
            Sprite(x, y, GoombaSpriteData, 16, 16, 0);

        if (enemy.Type == EnemyBoss)
        {
            Rectangle(90, 14, 140, 5, 8);
            Rectangle(91, 15, enemy.HitPoints * 17, 3, 12);
        }
    }
}

void MarioGameplay::DrawCoins()
{
    for (int i = 0; i < MaxCoins; ++i)
    {
        const Coin& coin = m_CoinsPool[i];

        if (!coin.Alive)
            continue;

        int x = WorldToScreenX(coin.X / FixedOne);
        int y = coin.Y / FixedOne;

        Rectangle(x + 4, y, 6, 12, 14);
        Rectangle(x + 2, y + 2, 2, 8, 6);
        Rectangle(x + 10, y + 2, 2, 8, 6);
        Rectangle(x + 6, y + 3, 2, 6, 15);
    }
}

void MarioGameplay::DrawFireballs()
{
    for (int i = 0; i < MaxFireballs; ++i)
    {
        const Fireball& fireball = m_Fireballs[i];

        if (!fireball.Alive)
            continue;

        int x = WorldToScreenX(fireball.X / FixedOne);
        int y = fireball.Y / FixedOne;

        Rectangle(x - 3, y - 3, 7, 7, 14);
        Rectangle(x - 1, y - 1, 3, 3, 15);
    }
}

void MarioGameplay::DrawParticles()
{
    for (int i = 0; i < MaxParticles; ++i)
    {
        const Particle& particle = m_Particles[i];

        if (!particle.Alive)
            continue;

        int x = WorldToScreenX(particle.X / FixedOne);
        int y = particle.Y / FixedOne;

        Pixel(x, y, particle.Color);
    }
}

void MarioGameplay::DrawHud()
{
    char text[32];

    Rectangle(0, 0, ScreenWidth, 18, 0);

    sprintf(text, "SCORE %06d", m_Score);
    Text(4, 5, text, 15);

    sprintf(text, "COINS %03d", m_Coins);
    Text(112, 5, text, 14);

    sprintf(text, "LIVES %d", m_Lives);
    Text(218, 5, text, 10);

    sprintf(text, "TIME %03d", m_TimeRemaining);
    Text(250, 184, text, m_TimeRemaining <= 30 ? 12 : 15);

    if (m_BossActive)
        Text(118, 24, "BOSS", 12);
}

void MarioGameplay::DrawTitle()
{
    DrawBackground();

    Text(76, 38, "SUPER MARIO", 14, 3);
    Text(94, 78, "486 EDITION", 11, 2);
    Text(72, 120, "PRESS ENTER TO START", 15);
    Text(92, 143, "ARROWS MOVE", 10);
    Text(92, 155, "SPACE JUMP", 10);
    Text(92, 167, "CTRL FIRE", 10);
}

void MarioGameplay::DrawAttract()
{
    DrawBackground();
    DrawTerrain();
    DrawCoins();
    DrawEnemies();
    DrawPlayer();

    Text(96, 8, "DEMO MODE", 14);
    Text(76, 184, "PRESS ENTER TO PLAY", 15);
}

void MarioGameplay::DrawGameOver()
{
    DrawBackground();

    Text(88, 55, "GAME OVER", 12, 3);

    char text[32];

    sprintf(text, "SCORE %06d", m_Score);
    Text(104, 112, text, 15);

    sprintf(text, "HIGH %06d", m_HighScore);
    Text(104, 128, text, 14);

    Text(72, 160, "PRESS ENTER TO CONTINUE", 15);
}

void MarioGameplay::Draw()
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth)
        return;

    if (m_State == StateTitle)
    {
        DrawTitle();
        return;
    }

    if (m_State == StateGameOver)
    {
        DrawGameOver();
        return;
    }

    DrawBackground();
    DrawTerrain();
    DrawCoins();
    DrawEnemies();
    DrawFireballs();
    DrawParticles();
    DrawPlayer();
    DrawHud();

    if (m_State == StateAttract)
        Text(112, 24, "DEMO", 14);

    if (m_DeathTimer > 0)
        Text(132, 86, "OUCH!", 12, 2);
}

}
