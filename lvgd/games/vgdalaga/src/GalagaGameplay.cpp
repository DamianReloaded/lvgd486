
#include "Galaga.hpp"
#include <string.h>
#include <stdio.h>

namespace Galaga
{

static const int SinTable[32] =
{
    0, 50, 98, 142, 181, 213, 237, 251,
    256, 251, 237, 213, 181, 142, 98, 50,
    0, -50, -98, -142, -181, -213, -237, -251,
    -256, -251, -237, -213, -181, -142, -98, -50
};

static const uint8_t BeeSprite[8] =
{
    0x18, 0x3C, 0x7E, 0xDB, 0xFF, 0x24, 0x5A, 0x42
};

static const uint8_t ButterflySprite[8] =
{
    0x66, 0xFF, 0xDB, 0x7E, 0x3C, 0x7E, 0x24, 0x66
};

static const uint8_t BossSprite[8] =
{
    0x3C, 0x7E, 0xDB, 0xFF, 0xFF, 0x7E, 0x5A, 0x24
};

static const uint8_t PlayerSprite[8] =
{
    0x18, 0x3C, 0x7E, 0xFF, 0xDB, 0x18, 0x3C, 0x24
};

//-----------------------------------------------------------------------------
// Construction and initialization
//-----------------------------------------------------------------------------

GalagaGameplay::GalagaGameplay()
{
    memset(this, 0, sizeof(*this));
}

void GalagaGameplay::Initialize(uint8_t* frameBuffer, int pitch, SoundCallback callback, void* context)
{
    m_FrameBuffer = frameBuffer;
    m_Pitch = pitch;
    m_SoundCallback = callback;
    m_SoundContext = context;

    m_HighScore = 0;
    m_State = StateTitle;
    m_Score = 0;
    m_Level = 1;
    m_Lives = 3;

    m_Tick = 0;
    m_PlayerX = (ScreenWidth / 2) * FixedOne;
    m_PlayerY = 178 * FixedOne;
    m_PlayerCooldown = 0;
    m_PlayerInvulnerable = 0;
    m_TransitionTimer = 0;

    m_FormationOffset = 0;
    m_FormationVelocity = 0;

    m_EnemiesRemaining = 0;
    m_EnemyAttackTimer = 0;
    m_EnemyFireTimer = 0;
    m_ActiveAttackers = 0;
    m_MaxAttackers = 1;

    m_FormationDirection = 1;

    memset(m_Enemies, 0, sizeof(m_Enemies));
    memset(m_PlayerShots, 0, sizeof(m_PlayerShots));
    memset(m_EnemyShots, 0, sizeof(m_EnemyShots));

    for (int i = 0; i < MaxStars; ++i)
    {
        m_Stars[i].X = (i * 67 + 19) % ScreenWidth;
        m_Stars[i].Y = (i * 43 + 7) % ScreenHeight;
        m_Stars[i].Speed = 1 + (i % 3);
        m_Stars[i].Color = static_cast<uint8_t>(7 + (i % 8));
    }
}

void GalagaGameplay::EmitSound(int sound)
{
    if (m_SoundCallback)
        m_SoundCallback(m_SoundContext, sound);
}

int GalagaGameplay::GetState() const
{
    return m_State;
}

int GalagaGameplay::GetScore() const
{
    return m_Score;
}

int GalagaGameplay::GetLevel() const
{
    return m_Level;
}

int GalagaGameplay::GetLives() const
{
    return m_Lives;
}

//-----------------------------------------------------------------------------
// Game initialization
//-----------------------------------------------------------------------------

void GalagaGameplay::ResetGame()
{
    m_Score = 0;
    m_Level = 1;
    m_Lives = 3;

    m_PlayerX = (ScreenWidth / 2) * FixedOne;
    m_PlayerY = 178 * FixedOne;

    m_PlayerCooldown = 0;
    m_PlayerInvulnerable = 90;
    m_TransitionTimer = 0;

    memset(m_PlayerShots, 0, sizeof(m_PlayerShots));
    memset(m_EnemyShots, 0, sizeof(m_EnemyShots));

    StartLevel();
    EmitSound(SoundStart);
}

void GalagaGameplay::StartLevel()
{
    memset(m_Enemies, 0, sizeof(m_Enemies));
    memset(m_PlayerShots, 0, sizeof(m_PlayerShots));
    memset(m_EnemyShots, 0, sizeof(m_EnemyShots));

    m_EnemiesRemaining = MaxEnemies;

    m_FormationOffset = 0;
    m_FormationVelocity = 0;

    m_EnemyAttackTimer = 120;
    m_EnemyFireTimer = 150;
    m_ActiveAttackers = 0;

    m_FormationDirection = 1;

    m_MaxAttackers = m_Level;

    if (m_MaxAttackers > 10)
        m_MaxAttackers = 10;

    if (m_MaxAttackers > MaxEnemies)
        m_MaxAttackers = MaxEnemies;

    for (int i = 0; i < MaxEnemies; ++i)
    {
        const int row = i / 8;
        const int column = i % 8;

        const int type = row == 0 ? EnemyBoss :
                         row < 3 ? EnemyButterfly : EnemyBee;

        const int x = 48 + column * 32;
        const int y = 28 + row * 17;

        SpawnEnemy(i, type, x, y);
    }

    EmitSound(SoundLevel);
}

void GalagaGameplay::SpawnEnemy(int index, int type, int x, int y)
{
    if (index < 0 || index >= MaxEnemies)
        return;

    Enemy& enemy = m_Enemies[index];

    memset(&enemy, 0, sizeof(enemy));

    enemy.Type = type;
    enemy.State = EnemyEntering;

    enemy.X = x * FixedOne;
    enemy.Y = (-20 - (index % 5) * 12) * FixedOne;

    enemy.HomeX = x * FixedOne;
    enemy.HomeY = y * FixedOne;

    enemy.Hp = type == EnemyBoss ? 2 : 1;

    enemy.Value = type == EnemyBoss ? 150 :
                  type == EnemyButterfly ? 80 : 50;

    enemy.Angle = (index * 7) & 31;
    enemy.AngularSpeed = (index & 1) ? 1 : -1;

    enemy.OrbitTicks = 0;
    enemy.FireTimer = 0;
    enemy.Frame = 0;

    enemy.Alive = true;
}

//-----------------------------------------------------------------------------
// Main update
//-----------------------------------------------------------------------------

void GalagaGameplay::Update(const GameInput& input)
{
    ++m_Tick;

    UpdateStars();

    if (m_State == StateTitle)
    {
        if (input.Start || input.Fire)
        {
            ResetGame();
            m_State = StatePlaying;
        }

        return;
    }

    if (m_State == StateGameOver || m_State == StateVictory)
    {
        if (input.Start || input.Fire)
            m_State = StateTitle;

        return;
    }

    if (m_State != StatePlaying)
        return;

    UpdatePlaying(input);
}

void GalagaGameplay::UpdatePlaying(const GameInput& input)
{
    if (m_TransitionTimer > 0)
    {
        --m_TransitionTimer;

        if (m_TransitionTimer == 0)
        {
            ++m_Level;
            StartLevel();
        }

        return;
    }

    UpdatePlayer(input);
    UpdateEnemies();
    UpdateAttacks();
    UpdateProjectiles();
    CheckCollisions();

    if (m_EnemiesRemaining <= 0)
    {
        memset(m_PlayerShots, 0, sizeof(m_PlayerShots));
        memset(m_EnemyShots, 0, sizeof(m_EnemyShots));

        m_TransitionTimer = 90;
        return;
    }

    if (m_Lives <= 0)
    {
        m_State = StateGameOver;

        if (m_Score > m_HighScore)
            m_HighScore = m_Score;
    }
}

//-----------------------------------------------------------------------------
// Player
//-----------------------------------------------------------------------------

void GalagaGameplay::UpdatePlayer(const GameInput& input)
{
    const int movementSpeed = FixedOne * 2;

    if (input.Left)
        m_PlayerX -= movementSpeed;

    if (input.Right)
        m_PlayerX += movementSpeed;

    const int minimumX = 12 * FixedOne;
    const int maximumX = (ScreenWidth - 12) * FixedOne;

    if (m_PlayerX < minimumX)
        m_PlayerX = minimumX;

    if (m_PlayerX > maximumX)
        m_PlayerX = maximumX;

    if (m_PlayerCooldown > 0)
        --m_PlayerCooldown;

    if (m_PlayerInvulnerable > 0)
        --m_PlayerInvulnerable;

    if (input.Fire && m_PlayerCooldown == 0)
    {
        FirePlayerShot(m_PlayerX / FixedOne - 4);
        FirePlayerShot(m_PlayerX / FixedOne + 4);

        m_PlayerCooldown = 12;
        EmitSound(SoundShoot);
    }
}

void GalagaGameplay::FirePlayerShot(int x)
{
    int activeShots = 0;

    for (int i = 0; i < MaxPlayerShots; ++i)
    {
        if (m_PlayerShots[i].Alive)
            ++activeShots;
    }

    if (activeShots >= 3)
        return;

    for (int i = 0; i < MaxPlayerShots; ++i)
    {
        Projectile& shot = m_PlayerShots[i];

        if (shot.Alive)
            continue;

        shot.X = x * FixedOne;
        shot.Y = m_PlayerY - 8 * FixedOne;
        shot.Speed = FixedOne * 2;
        shot.Alive = true;

        return;
    }
}

//-----------------------------------------------------------------------------
// Enemy projectiles
//-----------------------------------------------------------------------------

void GalagaGameplay::FireEnemyShot(Enemy& enemy)
{
    for (int i = 0; i < MaxEnemyShots; ++i)
    {
        Projectile& shot = m_EnemyShots[i];

        if (shot.Alive)
            continue;

        shot.X = enemy.X;
        shot.Y = enemy.Y + 5 * FixedOne;

        shot.Speed = FixedOne * 3 / 4 + m_Level * 4;

        if (shot.Speed > FixedOne * 5 / 4)
            shot.Speed = FixedOne * 5 / 4;

        shot.Alive = true;

        return;
    }
}

//-----------------------------------------------------------------------------
// Enemy movement
//-----------------------------------------------------------------------------

void GalagaGameplay::UpdateEnemies()
{
    const int maximumVelocity = FixedOne / 4;
    const int acceleration = FixedOne / 128;
    const int maximumOffset = 12 * FixedOne;

    const int targetVelocity =
        m_FormationDirection * maximumVelocity;

    if (m_FormationVelocity < targetVelocity)
    {
        m_FormationVelocity += acceleration;

        if (m_FormationVelocity > targetVelocity)
            m_FormationVelocity = targetVelocity;
    }
    else if (m_FormationVelocity > targetVelocity)
    {
        m_FormationVelocity -= acceleration;

        if (m_FormationVelocity < targetVelocity)
            m_FormationVelocity = targetVelocity;
    }

    m_FormationOffset += m_FormationVelocity;

    if (m_FormationOffset >= maximumOffset)
    {
        m_FormationOffset = maximumOffset;
        m_FormationDirection = -1;
    }
    else if (m_FormationOffset <= -maximumOffset)
    {
        m_FormationOffset = -maximumOffset;
        m_FormationDirection = 1;
    }

    for (int i = 0; i < MaxEnemies; ++i)
    {
        Enemy& enemy = m_Enemies[i];

        if (!enemy.Alive)
            continue;

        ++enemy.Frame;

        switch (enemy.State)
        {
            case EnemyEntering:
            {
                enemy.Y += FixedOne / 4;

                if (enemy.Y >= enemy.HomeY)
                {
                    enemy.Y = enemy.HomeY;
                    enemy.State = EnemyFormation;
                }

                break;
            }

            case EnemyFormation:
            {
                enemy.X = enemy.HomeX + m_FormationOffset;
                enemy.Y = enemy.HomeY;
                break;
            }

            case EnemyOrbiting:
            {
                ++enemy.OrbitTicks;

                if ((enemy.OrbitTicks & 7) == 0)
                {
                    enemy.Angle =
                        (enemy.Angle + enemy.AngularSpeed + 32) & 31;
                }

                enemy.CenterY += FixedOne / 32;

                enemy.X = enemy.CenterX +
                    (SinTable[(enemy.Angle + 8) & 31] *
                     enemy.RadiusX) / 256;

                enemy.Y = enemy.CenterY +
                    (SinTable[enemy.Angle] *
                     enemy.RadiusY) / 256;

                if (enemy.OrbitTicks >= 256)
                    enemy.State = EnemyReturning;

                break;
            }

            case EnemyReturning:
            {
                const int dx = enemy.HomeX - enemy.X;
                const int dy = enemy.HomeY - enemy.Y;

                enemy.X += dx / 24;
                enemy.Y += dy / 24;

                if (dx >= -FixedOne / 4 && dx <= FixedOne / 4 &&
                    dy >= -FixedOne / 4 && dy <= FixedOne / 4)
                {
                    enemy.X = enemy.HomeX;
                    enemy.Y = enemy.HomeY;
                    enemy.State = EnemyFormation;
                }

                break;
            }

            default:
                break;
        }

        if (enemy.State == EnemyFormation)
        {
            if (enemy.X < 24 * FixedOne)
                enemy.X = 24 * FixedOne;

            if (enemy.X > 296 * FixedOne)
                enemy.X = 296 * FixedOne;
        }
    }
}

//-----------------------------------------------------------------------------
// Enemy attack scheduling
//-----------------------------------------------------------------------------

int GalagaGameplay::GetActiveAttackers() const
{
    int count = 0;

    for (int i = 0; i < MaxEnemies; ++i)
    {
        const Enemy& enemy = m_Enemies[i];

        if (!enemy.Alive)
            continue;

        if (enemy.State == EnemyOrbiting ||
            enemy.State == EnemyReturning)
        {
            ++count;
        }
    }

    return count;
}

void GalagaGameplay::StartEnemyAttack()
{
    if (GetActiveAttackers() >= m_MaxAttackers)
        return;

    int candidates[MaxEnemies];
    int count = 0;

    for (int i = 0; i < MaxEnemies; ++i)
    {
        const Enemy& enemy = m_Enemies[i];

        if (enemy.Alive && enemy.State == EnemyFormation)
            candidates[count++] = i;
    }

    if (count == 0)
        return;

    const uint32_t randomValue =
        static_cast<uint32_t>(m_Tick) * 1103515245U +
        static_cast<uint32_t>(m_Level) * 12345U;

    const int selected = candidates[(randomValue >> 16) % count];

    Enemy& enemy = m_Enemies[selected];

    enemy.State = EnemyOrbiting;

    enemy.CenterX = enemy.X;
    enemy.CenterY = enemy.Y;

    enemy.RadiusX = (20 + (selected % 4) * 4) * FixedOne;
    enemy.RadiusY = (12 + (selected % 3) * 3) * FixedOne;

    enemy.Angle = (m_Tick + selected * 5) & 31;
    enemy.AngularSpeed = (selected & 1) ? 1 : -1;
    enemy.OrbitTicks = 0;
}

void GalagaGameplay::UpdateAttacks()
{
    if (m_EnemyAttackTimer > 0)
        --m_EnemyAttackTimer;

    if (m_EnemyAttackTimer == 0)
    {
        StartEnemyAttack();

        int interval = 180 - m_Level * 5;

        if (interval < 45)
            interval = 45;

        m_EnemyAttackTimer = interval;
    }

    if (m_EnemyFireTimer > 0)
        --m_EnemyFireTimer;

    if (m_EnemyFireTimer == 0)
    {
        int candidates[MaxEnemies];
        int count = 0;

        for (int i = 0; i < MaxEnemies; ++i)
        {
            const Enemy& enemy = m_Enemies[i];

            if (!enemy.Alive)
                continue;

            if (enemy.State == EnemyFormation ||
                enemy.State == EnemyOrbiting ||
                enemy.State == EnemyReturning)
            {
                candidates[count++] = i;
            }
        }

        if (count > 0)
        {
            const uint32_t randomValue =
                static_cast<uint32_t>(m_Tick) * 1664525U +
                static_cast<uint32_t>(m_Level) * 1013904223U;

            const int selected = candidates[(randomValue >> 16) % count];

            FireEnemyShot(m_Enemies[selected]);
        }

        int interval = 180 - m_Level * 6;

        if (interval < 40)
            interval = 40;

        const uint32_t variation =
            (static_cast<uint32_t>(m_Tick) * 2654435761U >> 16) % 30;

        m_EnemyFireTimer = interval + static_cast<int>(variation);
    }

    m_ActiveAttackers = GetActiveAttackers();
}

//-----------------------------------------------------------------------------
// Projectiles
//-----------------------------------------------------------------------------

void GalagaGameplay::UpdateProjectiles()
{
    for (int i = 0; i < MaxPlayerShots; ++i)
    {
        Projectile& shot = m_PlayerShots[i];

        if (!shot.Alive)
            continue;

        shot.Y -= shot.Speed;

        if (shot.Y < 0)
            shot.Alive = false;
    }

    for (int i = 0; i < MaxEnemyShots; ++i)
    {
        Projectile& shot = m_EnemyShots[i];

        if (!shot.Alive)
            continue;

        shot.Y += shot.Speed;

        if (shot.Y >= ScreenHeight * FixedOne)
            shot.Alive = false;
    }
}

//-----------------------------------------------------------------------------
// Damage and collisions
//-----------------------------------------------------------------------------

void GalagaGameplay::DamagePlayer()
{
    if (m_PlayerInvulnerable > 0)
        return;

    --m_Lives;

    m_PlayerInvulnerable = 100;

    memset(m_EnemyShots, 0, sizeof(m_EnemyShots));

    EmitSound(SoundPlayerHit);
}

void GalagaGameplay::CheckCollisions()
{
    // Player shots against enemies.
    for (int s = 0; s < MaxPlayerShots; ++s)
    {
        Projectile& shot = m_PlayerShots[s];

        if (!shot.Alive)
            continue;

        for (int e = 0; e < MaxEnemies; ++e)
        {
            Enemy& enemy = m_Enemies[e];

            if (!enemy.Alive)
                continue;

            const int dx = shot.X - enemy.X;
            const int dy = shot.Y - enemy.Y;

            const int collisionRadius = 6 * FixedOne;

            if (dx < -collisionRadius || dx > collisionRadius ||
                dy < -collisionRadius || dy > collisionRadius)
            {
                continue;
            }

            shot.Alive = false;

            --enemy.Hp;

            EmitSound(SoundEnemyHit);

            if (enemy.Hp <= 0)
            {
                enemy.Alive = false;

                if (m_EnemiesRemaining > 0)
                    --m_EnemiesRemaining;

                m_Score += enemy.Value;

                EmitSound(SoundEnemyKilled);
            }

            break;
        }
    }

    // Enemy shots against player.
    for (int s = 0; s < MaxEnemyShots; ++s)
    {
        Projectile& shot = m_EnemyShots[s];

        if (!shot.Alive)
            continue;

        if (shot.X >= m_PlayerX - 5 * FixedOne &&
            shot.X <= m_PlayerX + 5 * FixedOne &&
            shot.Y >= m_PlayerY - 5 * FixedOne &&
            shot.Y <= m_PlayerY + 5 * FixedOne)
        {
            shot.Alive = false;
            DamagePlayer();
        }
    }

    // Diving enemies against player.
    for (int e = 0; e < MaxEnemies; ++e)
    {
        Enemy& enemy = m_Enemies[e];

        if (!enemy.Alive || enemy.State != EnemyOrbiting)
            continue;

        const int dx = enemy.X - m_PlayerX;
        const int dy = enemy.Y - m_PlayerY;

        const int collisionRadius = 8 * FixedOne;

        if (dx >= -collisionRadius && dx <= collisionRadius &&
            dy >= -collisionRadius && dy <= collisionRadius)
        {
            DamagePlayer();
        }
    }
}

//-----------------------------------------------------------------------------
// Background
//-----------------------------------------------------------------------------

void GalagaGameplay::UpdateStars()
{
    for (int i = 0; i < MaxStars; ++i)
    {
        Star& star = m_Stars[i];

        star.Y += star.Speed;

        if (star.Y >= ScreenHeight)
        {
            star.Y = 0;
            star.X = (star.X * 37 + i * 19 + 11) % ScreenWidth;
        }
    }
}

//-----------------------------------------------------------------------------
// Drawing primitives
//-----------------------------------------------------------------------------

void GalagaGameplay::Clear(uint8_t color)
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth)
        return;

    for (int y = 0; y < ScreenHeight; ++y)
        memset(m_FrameBuffer + y * m_Pitch, color, ScreenWidth);
}

void GalagaGameplay::Pixel(int x, int y, uint8_t color)
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth)
        return;

    if (x < 0 || x >= ScreenWidth ||
        y < 0 || y >= ScreenHeight)
    {
        return;
    }

    m_FrameBuffer[y * m_Pitch + x] = color;
}

void GalagaGameplay::Rectangle(int x, int y, int width, int height, uint8_t color)
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth)
        return;

    if (width <= 0 || height <= 0)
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
    {
        memset(m_FrameBuffer + (y + row) * m_Pitch + x, color, width);
    }
}

//-----------------------------------------------------------------------------
// Sprites
//-----------------------------------------------------------------------------

void GalagaGameplay::Sprite(int x, int y, int type, int frame, int rotation, uint8_t color)
{
    const uint8_t* source;

    if (type == 3)
        source = PlayerSprite;
    else if (type == EnemyBoss)
        source = BossSprite;
    else if (type == EnemyButterfly)
        source = ButterflySprite;
    else
        source = BeeSprite;

    const int angle = (rotation & 15) * 2;
    const int cosine = SinTable[(angle + 8) & 31];
    const int sine = SinTable[angle];

    for (int dy = -5; dy <= 5; ++dy)
    {
        for (int dx = -5; dx <= 5; ++dx)
        {
            const int sourceX = (dx * cosine + dy * sine) / 256 + 4;
            const int sourceY = (-dx * sine + dy * cosine) / 256 + 4;

            if (sourceX < 0 || sourceX >= 8 ||
                sourceY < 0 || sourceY >= 8)
            {
                continue;
            }

            if (source[sourceY] & (0x80 >> sourceX))
                Pixel(x + dx, y + dy, color);
        }
    }

    (void)frame;
}

//-----------------------------------------------------------------------------
// Text
//-----------------------------------------------------------------------------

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

void GalagaGameplay::Text(int x, int y, const char* text, uint8_t color, int scale)
{
    if (!text || scale <= 0)
        return;

    while (*text)
    {
        const char c = *text++;

        for (int row = 0; row < 5; ++row)
        {
            const uint8_t bits = GetGlyphRow(c, row);

            for (int col = 0; col < 3; ++col)
            {
                if (bits & (4 >> col))
                {
                    Rectangle(x + col * scale, y + row * scale,
                              scale, scale, color);
                }
            }
        }

        x += 4 * scale;

        if (x >= ScreenWidth)
            break;
    }
}

//-----------------------------------------------------------------------------
// Drawing: background and objects
//-----------------------------------------------------------------------------

void GalagaGameplay::DrawStars()
{
    for (int i = 0; i < MaxStars; ++i)
        Pixel(m_Stars[i].X, m_Stars[i].Y, m_Stars[i].Color);
}

void GalagaGameplay::DrawPlayer()
{
    if (m_PlayerInvulnerable > 0 && (m_Tick & 4))
        return;

    const int x = m_PlayerX / FixedOne;
    const int y = m_PlayerY / FixedOne;

    Sprite(x, y, 3, 0, 0, 15);

    Rectangle(x - 1, y + 6, 3, 3, 12);
}

void GalagaGameplay::DrawEnemies()
{
    for (int i = 0; i < MaxEnemies; ++i)
    {
        const Enemy& enemy = m_Enemies[i];

        if (!enemy.Alive)
            continue;

        int rotation = 0;

        if (enemy.State == EnemyOrbiting)
        {
            rotation = enemy.Angle +
                       (enemy.AngularSpeed > 0 ? 8 : 24);
        }

        const int color = enemy.Type == EnemyBoss ? 14 :
                          enemy.Type == EnemyButterfly ? 13 : 10;

        Sprite(enemy.X / FixedOne, enemy.Y / FixedOne,
               enemy.Type, enemy.Frame / 8, rotation,
               static_cast<uint8_t>(color));
    }
}

void GalagaGameplay::DrawProjectiles()
{
    for (int i = 0; i < MaxPlayerShots; ++i)
    {
        const Projectile& shot = m_PlayerShots[i];

        if (shot.Alive)
        {
            Rectangle(shot.X / FixedOne, shot.Y / FixedOne,
                      2, 6, 14);
        }
    }

    for (int i = 0; i < MaxEnemyShots; ++i)
    {
        const Projectile& shot = m_EnemyShots[i];

        if (shot.Alive)
        {
            Rectangle(shot.X / FixedOne, shot.Y / FixedOne,
                      3, 5, 12);
        }
    }
}

//-----------------------------------------------------------------------------
// HUD and screens
//-----------------------------------------------------------------------------

void GalagaGameplay::DrawHud()
{
    char text[32];

    sprintf(text, "SCORE %06d", m_Score);
    Text(5, 5, text, 15);

    sprintf(text, "HI %06d", m_HighScore);
    Text(112, 5, text, 14);

    sprintf(text, "LEVEL %02d", m_Level);
    Text(235, 5, text, 11);

    sprintf(text, "LIVES %d", m_Lives);
    Text(5, 190, text, 10);
}

void GalagaGameplay::DrawTitle()
{
    Text(92, 42, "GALAGA", 14, 3);
    Text(83, 82, "486 ARCADE", 11, 2);
    Text(76, 125, "PRESS FIRE TO START", 15);
    Text(100, 148, "ARROWS MOVE", 10);
    Text(100, 160, "SPACE FIRE", 10);
}

void GalagaGameplay::DrawGameOver()
{
    Text(103, 70, "GAME OVER", 12, 2);
    Text(84, 110, "PRESS FIRE", 15);
    Text(84, 124, "TO CONTINUE", 15);
}

void GalagaGameplay::Draw()
{
    if (!m_FrameBuffer || m_Pitch < ScreenWidth)
        return;

    Clear(0);
    DrawStars();

    if (m_State == StateTitle)
    {
        DrawTitle();
        return;
    }

    if (m_State == StateGameOver)
    {
        DrawGameOver();
        DrawHud();
        return;
    }

    if (m_State == StateVictory)
    {
        Text(100, 75, "VICTORY", 14, 2);
        Text(84, 115, "PRESS FIRE", 15);
        DrawHud();
        return;
    }

    if (m_TransitionTimer > 0)
    {
        DrawHud();
        return;
    }

    DrawEnemies();
    DrawProjectiles();
    DrawPlayer();
    DrawHud();
}


}
