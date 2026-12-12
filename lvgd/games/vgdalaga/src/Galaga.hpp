
#ifndef GALAGA_HPP
#define GALAGA_HPP

#include <stdint.h>

namespace vgd
{
    class AudioMixer;
}

namespace Galaga
{

static const int ScreenWidth = 320;
static const int ScreenHeight = 200;
static const int MaxEnemies = 40;
static const int MaxPlayerShots = 16;
static const int MaxEnemyShots = 24;
static const int MaxStars = 48;
static const int FixedOne = 256;
static const int RotationCount = 16;

enum GameState
{
    StateTitle,
    StatePlaying,
    StateGameOver,
    StateVictory
};

enum EnemyType
{
    EnemyBee,
    EnemyButterfly,
    EnemyBoss
};

enum EnemyState
{
    EnemyInactive,
    EnemyEntering,
    EnemyFormation,
    EnemyOrbiting,
    EnemyStraight,
    EnemyReturning
};

enum SoundEvent
{
    SoundStart,
    SoundShoot,
    SoundEnemyHit,
    SoundEnemyKilled,
    SoundPlayerHit,
    SoundBonus,
    SoundLevel
};

struct GameInput
{
    bool Left;
    bool Right;
    bool Fire;
    bool Start;
    bool Escape;

    GameInput() : Left(false), Right(false), Fire(false), Start(false), Escape(false) {}
};

struct Enemy
{
    int Type;
    int State;
    int X;
    int Y;
    int HomeX;
    int HomeY;
    int CenterX;
    int CenterY;
    int RadiusX;
    int RadiusY;
    int Angle;
    int AngularSpeed;
    int OrbitTicks;
    int Hp;
    int Value;
    int Frame;
    int FireTimer;
    bool Alive;
    int VelocityX;
    int VelocityY;
};

struct Projectile
{
    int X;
    int Y;
    int Speed;
    bool Alive;
};

struct Star
{
    int X;
    int Y;
    int Speed;
    uint8_t Color;
};

class GalagaGameplay
{
public:
    typedef void (*SoundCallback)(void*, int);

    GalagaGameplay();
    void Initialize(uint8_t* frameBuffer, int pitch, SoundCallback callback, void* context);
    void Update(const GameInput& input);
    void Draw();
    int GetState() const;
    int GetScore() const;
    int GetLevel() const;
    int GetLives() const;

private:
    uint8_t* m_FrameBuffer;
    int m_Pitch;
    SoundCallback m_SoundCallback;
    void* m_SoundContext;

    int m_State;
    int m_Score;
    int m_Level;
    int m_Lives;
    int m_HighScore;
    int m_PlayerX;
    int m_PlayerY;
    int m_PlayerCooldown;
    int m_PlayerInvulnerable;
    int m_EnemyFireTimer;
    int m_EnemyAttackTimer;
    int m_EnemiesRemaining;
    int m_MaxAttackers;
    int m_ActiveAttackers;
    int m_Tick;
    int m_FormationOffset;
    int m_FormationDirection;
    int m_FormationVelocity;
    int m_TransitionTimer;

    Enemy m_Enemies[MaxEnemies];
    Projectile m_PlayerShots[MaxPlayerShots];
    Projectile m_EnemyShots[MaxEnemyShots];
    Star m_Stars[MaxStars];

    void ResetGame();
    void StartLevel();
    void UpdatePlaying(const GameInput& input);
    void UpdatePlayer(const GameInput& input);
    void UpdateEnemies();
    void UpdateProjectiles();
    void UpdateStars();
    void UpdateAttacks();
    void SpawnEnemy(int index, int type, int x, int y);
    void StartEnemyAttack();
    void FireEnemyShot(Enemy& enemy);
    void FirePlayerShot(int x);
    void DamagePlayer();
    void CheckCollisions();
    void EmitSound(int sound);
    int GetActiveAttackers() const;

    void Clear(uint8_t color);
    void Pixel(int x, int y, uint8_t color);
    void Rectangle(int x, int y, int width, int height, uint8_t color);
    void Sprite(int x, int y, int type, int frame, int rotation, uint8_t color);
    void Text(int x, int y, const char* text, uint8_t color, int scale = 1);
    void DrawHud();
    void DrawTitle();
    void DrawGameOver();
    void DrawEnemies();
    void DrawPlayer();
    void DrawProjectiles();
    void DrawStars();
};

class GalagaEngine
{
public:
    GalagaEngine();
    int Run(int argc, char* argv[]);

private:
    vgd::AudioMixer* m_Mixer;
    int m_SampleRate;

    void PlaySound(int event);
    static void SoundThunk(void* context, int event);

    uint64_t GetTimeNanoseconds() const;
};

}

#endif
