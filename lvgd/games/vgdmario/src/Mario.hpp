
#ifndef MARIO_HPP
#define MARIO_HPP

#include <stdint.h>

namespace vgd
{
    class AudioMixer;
}

namespace Mario
{

static const int ScreenWidth = 320;
static const int ScreenHeight = 200;
static const int FixedOne = 256;
static const int TileSize = 16;
static const int MapColumns = 128;
static const int MapRows = 13;
static const int ChunkWidth = 32;
static const int MaxEnemies = 16;
static const int MaxCoins = 64;
static const int MaxFireballs = 8;
static const int MaxParticles = 24;
static const int MaxStars = 24;
static const int MaxLives = 99;
static const int InitialLives = 3;
static const int CoinsPerLife = 100;
static const int InitialTimeSeconds = 100;
static const int BossDistance = 1000;

enum GameState
{
    StateTitle,
    StateAttract,
    StatePlaying,
    StateGameOver
};

enum TileType
{
    TileEmpty,
    TileGround,
    TileBrick,
    TileQuestion,
    TileUsedQuestion,
    TilePipeTopLeft,
    TilePipeTopRight,
    TilePipeLeft,
    TilePipeRight,
    TilePlatform
};

enum EnemyType
{
    EnemyGoomba,
    EnemyKoopa,
    EnemyBoss
};

enum SoundEvent
{
    SoundStart,
    SoundJump,
    SoundFireball,
    SoundCoin,
    SoundEnemyKilled,
    SoundPlayerHit,
    SoundExtraLife,
    SoundGameOver
};

struct GameInput
{
    bool Left;
    bool Right;
    bool Jump;
    bool Fire;
    bool Start;
    bool Escape;

    GameInput()
        : Left(false), Right(false), Jump(false), Fire(false),
          Start(false), Escape(false)
    {
    }
};

struct Player
{
    int X, Y;
    int VelocityX, VelocityY;
    int Width, Height;
    int Frame, AnimationTimer;
    int FireTimer, JumpTimer;
    bool OnGround, FacingRight, Alive;
    int JumpBufferTimer;
    int CoyoteTimer;
    bool JumpWasDown;
};

struct Enemy
{
    int Type;
    int X, Y;
    int VelocityX;
    int Width, Height;
    int Frame, AnimationTimer;
    int HitPoints;
    bool Alive, FacingRight;
};

struct Coin
{
    int X, Y;
    int Frame, AnimationTimer;
    bool Alive;
};

struct Fireball
{
    int X, Y;
    int VelocityX, VelocityY;
    int Frame;
    bool Alive;
};

struct Particle
{
    int X, Y;
    int VelocityX, VelocityY;
    int Life;
    uint8_t Color;
    bool Alive;
};

struct TerrainColumn
{
    int WorldColumn;
    uint8_t Tiles[MapRows];
};

struct Star
{
    int X, Y, Speed;
    uint8_t Color;
};

class MarioGameplay
{
public:
    typedef void (*SoundCallback)(void*, int);

    MarioGameplay();

    void Initialize(uint8_t* frameBuffer, int pitch,
                    SoundCallback callback, void* context);
    void Update(const GameInput& input);
    void Draw();

    int GetState() const;
    int GetScore() const;
    int GetCoins() const;
    int GetLives() const;
    int GetDistance() const;
    int GetHighScore() const;

private:
    uint8_t* m_FrameBuffer;
    int m_Pitch;
    SoundCallback m_SoundCallback;
    void* m_SoundContext;

    int m_State;
    int m_Score;
    int m_HighScore;
    int m_Coins;
    int m_Lives;
    int m_Distance;
    int m_Tick;
    int m_RandomSeed;
    int m_AttractTimer;
    int m_GameOverTimer;
    int m_DeathTimer;
    int m_ExtraLifeCounter;
    int m_CameraX;
    int m_PreviousCameraX;
    int m_GroundLevel;
    int m_GenerationColumn;
    int m_GenerationDifficulty;
    int m_BackgroundOffset;
    int m_CloudOffset;
    int m_AttractStartX;

    int m_TimeRemaining;
    int m_TimerFrame;
    int m_NextBossDistance;
    int m_BossActive;
    int m_BossIndex;
    int m_BossSpawnTimer;

    Player m_Player;
    TerrainColumn m_Terrain[MapColumns];
    Enemy m_Enemies[MaxEnemies];
    Coin m_CoinsPool[MaxCoins];
    Fireball m_Fireballs[MaxFireballs];
    Particle m_Particles[MaxParticles];
    Star m_Stars[MaxStars];

    void ResetGame();
    void ResetPlayer();
    void StartGame();
    void StartAttract();
    void UpdateTitle(const GameInput& input);
    void UpdateAttract(const GameInput& input);
    void UpdatePlaying(const GameInput& input);
    void UpdateGameOver(const GameInput& input);

    void UpdatePlayer(const GameInput& input);
    void UpdateEnemies();
    void UpdateCoins();
    void UpdateFireballs();
    void UpdateParticles();
    void UpdateCamera();
    void UpdateStars();
    void UpdateCountdown();
    void SpawnBoss();
    void DefeatBoss(int index);

    void GenerateInitialTerrain();
    void GenerateTerrainAhead();
    void GenerateColumn(int worldColumn);
    int GetTile(int worldColumn, int row) const;
    void SetTile(int worldColumn, int row, int tile);
    void GenerateObjects(int worldColumn);
    void SpawnEnemy(int type, int x, int y);
    void SpawnCoin(int x, int y);
    void SpawnFireball();
    void SpawnParticle(int x, int y, int velocityX,
                       int velocityY, uint8_t color);
    bool IsEnemySpawnValid(int x, int y, int width, int height,
    int ignoreEnemy = -1) const;

    void CheckPlayerCollisions();
    void CheckEnemyCollisions();
    void CheckFireballCollisions();
    bool IsSolidTile(int tile) const;
    bool IsPlayerOnSolid(int worldX, int worldY) const;
    void KillPlayer();
    void CollectCoin(int index);
    void AwardExtraLife();

    void EmitSound(int sound);
    int Random(int maximum);
    int RandomRange(int minimum, int maximum);
    int WorldToScreenX(int worldX) const;

    void Clear(uint8_t color);
    void Pixel(int x, int y, uint8_t color);
    void Rectangle(int x, int y, int width, int height, uint8_t color);
    void Sprite(int x, int y, const uint16_t* data,
                int width, int height, uint8_t transparent);
    void Text(int x, int y, const char* text,
              uint8_t color, int scale = 1);

    void DrawBackground();
    void DrawTerrain();
    void DrawPlayer();
    void DrawEnemies();
    void DrawCoins();
    void DrawFireballs();
    void DrawParticles();
    void DrawHud();
    void DrawTitle();
    void DrawAttract();
    void DrawGameOver();
};

class MarioEngine
{
public:
    MarioEngine();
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
