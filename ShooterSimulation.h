#pragma once
#include <PxPhysicsAPI.h>
#include <vector>

using namespace physx;

class SimpleErrorCallback : public PxErrorCallback {
public:
    void reportError(PxErrorCode::Enum code, const char* message, const char* file, int line) override {
        printf("PhysX Error: %s\n", message);
    }
};

struct Obstacle {
    PxRigidStatic* actor;
    PxVec3 position;
    PxVec3 halfExtents;
};

struct Bullet {
    PxRigidDynamic* actor;
    float lifetime;
};

struct ExplosionEffect {
    PxVec3 position;
    float timer;
    float maxTime;
};

struct Grenade {
    PxRigidDynamic* actor;
    float timer;
    bool exploded;
    float radius;
};

class ShooterSimulation {
public:
    ShooterSimulation();
    ~ShooterSimulation();

    void init();
    void update(float dt);

    void onKeyDown(unsigned char key) { keys[key] = true; }
    void onKeyUp(unsigned char key) { keys[key] = false; }

    std::vector<Obstacle>& getObstacles() { return obstacles; }
    std::vector<Bullet>& getBullets() { return bullets; }
    std::vector<Grenade>& getGrenades() { return grenades; }
    std::vector<ExplosionEffect>& getExplosions() { return explosions; }
    PxVec3 getPlayerPos() { return playerPos; }
    PxVec3 getPlayerDir() { return playerDir; }

    void shoot();
    void throwGrenade();
    void resetEnemy();
    void addMouseLook(float dx, float dy);
    

    bool isEnemyAlive() { return enemyAlive; }
    bool isRagdollActive() { return ragdollActive; }
    PxVec3 getEnemyPos();
    PxQuat getEnemyRot();

    std::vector<PxRigidDynamic*>& getRagdollParts() { return ragdollParts; }

private:
    void createGround();
    void createObstacles();
    void createEnemy();
    void createRagdoll();
    void clearRagdoll();
    bool raycastScene(const PxVec3& origin, const PxVec3& dir, float maxDist, PxRaycastBuffer& hit);
    bool lineOfSight(const PxVec3& a, const PxVec3& b);
    void explodeGrenade(Grenade& g);
    void updateAI(float dt);

    PxFoundation* foundation;
    PxPhysics* physics;
    PxScene* scene;
    PxMaterial* matGround;
    PxMaterial* matBox;
    PxMaterial* matEnemy;
    PxMaterial* matGrenade;

    std::vector<Obstacle> obstacles;
    std::vector<Bullet> bullets;
    std::vector<Grenade> grenades;
    std::vector<ExplosionEffect> explosions;

    PxRigidDynamic* enemy;
    bool enemyAlive;
    bool ragdollActive;
    std::vector<PxRigidDynamic*> ragdollParts;
    std::vector<PxD6Joint*> ragdollJoints;

    PxVec3 playerPos;
    PxVec3 playerDir;
    float playerAngleH;
    float playerAngleV;

    float shootCooldown;
    float shootTimer;
    float bulletSpread;
    float bulletSpeed;

    float grenadeForce;
    float grenadeDelay;
    float grenadeRadius;
    float grenadeForceMag;

    float aiViewRadius;

    bool keys[256];

    PxDefaultAllocator mAllocator;
};