#include "ShooterSimulation.h"
#include <cmath>
#include <cstdlib>

static SimpleErrorCallback gErrorCallback;

ShooterSimulation::ShooterSimulation()
    : foundation(nullptr), physics(nullptr), scene(nullptr)
    , matGround(nullptr), matBox(nullptr), matEnemy(nullptr), matGrenade(nullptr)
    , enemy(nullptr), enemyAlive(true), ragdollActive(false)
    , playerPos(0, 0, -8), playerDir(0, 0, 1)
    , playerAngleH(0), playerAngleV(0)
    , shootCooldown(0.15f), shootTimer(0)
    , bulletSpread(0.015f), bulletSpeed(200.0f)
    , grenadeForce(15.0f), grenadeDelay(2.5f)
    , grenadeRadius(15.0f), grenadeForceMag(800.0f)
    , aiViewRadius(15.0f)
{
    for (int i = 0; i < 256; i++) keys[i] = false;
}

ShooterSimulation::~ShooterSimulation() {
    clearRagdoll();
    if (enemy) { enemy->release(); enemy = nullptr; }
    for (auto& g : grenades) if (g.actor) { g.actor->release(); g.actor = nullptr; }
    for (auto& o : obstacles) if (o.actor) { o.actor->release(); o.actor = nullptr; }
    if (scene) scene->release();
    if (physics) physics->release();
    if (foundation) foundation->release();
}

void ShooterSimulation::init() {
    foundation = PxCreateFoundation(PX_PHYSICS_VERSION, mAllocator, gErrorCallback);
    physics = PxCreatePhysics(PX_PHYSICS_VERSION, *foundation, PxTolerancesScale());

    PxSceneDesc sd(physics->getTolerancesScale());
    sd.gravity = PxVec3(0, -9.81f, 0);
    sd.filterShader = PxDefaultSimulationFilterShader;
    PxDefaultCpuDispatcher* disp = PxDefaultCpuDispatcherCreate(2);
    sd.cpuDispatcher = disp;
    scene = physics->createScene(sd);

    matGround = physics->createMaterial(0.6f, 0.6f, 0.4f);
    matBox    = physics->createMaterial(0.5f, 0.5f, 0.3f);
    matEnemy  = physics->createMaterial(0.5f, 0.5f, 0.2f);
    matGrenade = physics->createMaterial(0.5f, 0.5f, 0.05f);

    createGround();
    createObstacles();
    createEnemy();
}

void ShooterSimulation::createGround() {
    PxBoxGeometry geom(50, 0.25f, 50);
    PxTransform tf(PxVec3(0, -0.25f, 0));
    PxRigidStatic* gnd = physics->createRigidStatic(tf);
    gnd->attachShape(*physics->createShape(geom, *matGround));
    gnd->setName("Ground");
    scene->addActor(*gnd);
}

void ShooterSimulation::createObstacles() {
    struct BoxDef { float x, z, sx, sy, sz; };
    BoxDef defs[] = {
        {-6,  4, 2, 3, 2},
        { 6,  4, 2, 3, 2},
        { 0,  6, 1.5f, 2.5f, 3},
        {-3, 10, 2, 2, 1.5f},
        { 4, 12, 2.5f, 3, 2.5f},
        {-8, 14, 1.5f, 2, 1.5f},
        { 7,  8, 1.5f, 2, 1.5f},
        { 0, -2, 3, 2, 1},
        {-10, 8, 2, 4, 2},
        { 10, 5, 2, 4, 2},
    };

    obstacles.clear();
    for (auto& d : defs) {
        PxBoxGeometry geom(d.sx / 2, d.sy / 2, d.sz / 2);
        PxTransform tf(PxVec3(d.x, d.sy / 2, d.z));
        PxRigidStatic* box = physics->createRigidStatic(tf);
        box->attachShape(*physics->createShape(geom, *matBox));
        box->setName("Obstacle");
        scene->addActor(*box);
        obstacles.push_back({ box, PxVec3(d.x, d.sy / 2, d.z), PxVec3(d.sx / 2, d.sy / 2, d.sz / 2) });
    }
}

void ShooterSimulation::createEnemy() {
    PxCapsuleGeometry cap(0.4f, 0.9f);
    PxQuat rot(PxPi / 2, PxVec3(0, 0, 1));
    PxTransform tf(PxVec3(0, 0.9f + 0.4f, 10), rot);
    enemy = physics->createRigidDynamic(tf);
    PxShape* shape = physics->createShape(cap, *matEnemy);
    shape->setName("Enemy");
    enemy->attachShape(*shape);
    enemy->setMass(80.0f);
    enemy->setLinearDamping(0.5f);
    enemy->setAngularDamping(0.9f);
    enemy->setRigidDynamicLockFlags(PxRigidDynamicLockFlag::eLOCK_ANGULAR_X | PxRigidDynamicLockFlag::eLOCK_ANGULAR_Y | PxRigidDynamicLockFlag::eLOCK_ANGULAR_Z);
    enemy->setName("Enemy");
    scene->addActor(*enemy);
    enemyAlive = true;
    ragdollActive = false;
}

PxVec3 ShooterSimulation::getEnemyPos() {
    if (enemy) return enemy->getGlobalPose().p;
    return PxVec3(0, 1.3f, 10);
}

PxQuat ShooterSimulation::getEnemyRot() {
    if (enemy) return enemy->getGlobalPose().q;
    return PxQuat(PxIdentity);
}

bool ShooterSimulation::raycastScene(const PxVec3& origin, const PxVec3& dir, float maxDist, PxRaycastBuffer& hit) {
    return scene->raycast(origin, dir, maxDist, hit);
}

bool ShooterSimulation::lineOfSight(const PxVec3& a, const PxVec3& b) {
    PxVec3 dir = b - a;
    float dist = dir.magnitude();
    if (dist < 0.01f) return true;
    dir.normalize();
    PxRaycastBuffer hit;
    if (raycastScene(a + dir * 0.1f, dir, dist - 0.2f, hit)) {
        if (hit.hasBlock) {
            const char* name = hit.block.actor->getName();
            if (name && strcmp(name, "Obstacle") == 0)
                return false;
        }
    }
    return true;
}

void ShooterSimulation::shoot() {
    if (shootTimer > 0) return;
    shootTimer = shootCooldown;

    PxVec3 spawnPos = playerPos + PxVec3(0, 1.5f, 0);
    PxVec3 dir = playerDir;
    dir.normalize();
    dir.y += 0.02f;
    dir.normalize();

    PxSphereGeometry bulletGeom(0.05f);
    PxTransform tf(spawnPos);
    PxRigidDynamic* bulletActor = physics->createRigidDynamic(tf);
    bulletActor->attachShape(*physics->createShape(bulletGeom, *matGrenade));
    bulletActor->setMass(0.1f);
    bulletActor->setLinearVelocity(dir * 300.0f);
    scene->addActor(*bulletActor);

    Bullet bullet;
    bullet.actor = bulletActor;
    bullet.lifetime = 2.0f;
    bullets.push_back(bullet);
}

void ShooterSimulation::throwGrenade() {
    PxSphereGeometry geom(0.15f);
    PxTransform tf(playerPos + PxVec3(0, 1.5f, 0) + playerDir * 0.5f);
    PxRigidDynamic* gActor = physics->createRigidDynamic(tf);
    gActor->attachShape(*physics->createShape(geom, *matGrenade));
    gActor->setMass(1.5f);
    gActor->setLinearDamping(0.2f);
    gActor->setAngularDamping(0.5f);
    gActor->setAngularVelocity(PxVec3(5, 2, 3));
    gActor->setName("Grenade");
    scene->addActor(*gActor);

    PxVec3 throwDir = playerDir;
    throwDir.y += 0.35f;
    throwDir.normalize();
    gActor->setLinearVelocity(throwDir * grenadeForce);

    Grenade g;
    g.actor = gActor;
    g.timer = 0;
    g.exploded = false;
    g.radius = grenadeRadius;
    grenades.push_back(g);

    printf("Grenade thrown!\n");
}

void ShooterSimulation::explodeGrenade(Grenade& g) {
    if (g.exploded || !g.actor) return;
    g.exploded = true;

    PxVec3 explPos = g.actor->getGlobalPose().p;
    printf(">>> GRENADE EXPLODED at (%.1f, %.1f, %.1f)!\n", explPos.x, explPos.y, explPos.z);

    ExplosionEffect fx;
    fx.position = explPos;
    fx.timer = 0;
    fx.maxTime = 0.5f;
    explosions.push_back(fx);

    scene->removeActor(*g.actor);
    g.actor->release();
    g.actor = nullptr;

    if (ragdollActive) {
        for (auto* part : ragdollParts) {
            PxVec3 partPos = part->getGlobalPose().p;
            float dist = (partPos - explPos).magnitude();
            if (dist < g.radius) {
                float factor = 1.0f - dist / g.radius;
                PxVec3 pushDir = (partPos - explPos);
                if (pushDir.magnitude() < 0.01f) pushDir = PxVec3(0, 1, 0);
                pushDir.normalize();
                pushDir.y = PxMax(pushDir.y, 0.5f);
                pushDir.normalize();
                part->addForce(pushDir * grenadeForceMag * factor * 0.5f, PxForceMode::eIMPULSE);
            }
        }
    }

    if (!ragdollActive && enemy) {
        PxVec3 ePos = enemy->getGlobalPose().p;
        float dist = (ePos - explPos).magnitude();

        if (dist < g.radius) {
            if (lineOfSight(explPos + PxVec3(0, 0.5f, 0), ePos)) {
                float factor = 1.0f - dist / g.radius;
                PxVec3 pushDir = (ePos - explPos);
                pushDir.y = 0;
                if (pushDir.magnitude() < 0.01f) pushDir = PxVec3(0, 1, 0);
                pushDir.normalize();
                pushDir.y = PxMax(pushDir.y, 0.5f);
                pushDir.normalize();

                float force = grenadeForceMag * factor;
                enemy->setRigidDynamicLockFlags(PxRigidDynamicLockFlag::Enum(0));
                enemy->addForce(pushDir * force, PxForceMode::eIMPULSE);

                printf(">>> EXPLOSION HIT! Enemy distance: %.1f, force: %.1f (wall check passed)\n", dist, force);
                enemyAlive = false;
                createRagdoll();
            } else {
                printf("Explosion blocked by wall (distance: %.1f)\n", dist);
            }
        }
    }
}

void ShooterSimulation::createRagdoll() {
    if (ragdollActive) return;

    PxVec3 basePos = enemy->getGlobalPose().p;
    PxVec3 enemyVel = enemy->getLinearVelocity();

    scene->removeActor(*enemy);
    enemy->release();
    enemy = nullptr;

    PxMaterial* mat = physics->createMaterial(0.5f, 0.5f, 0.2f);

    struct Part { const char* name; PxVec3 offset; PxGeometry* geom; float mass; };
    PxCapsuleGeometry headGeom(0.1f, 0.08f);
    PxCapsuleGeometry bodyGeom(0.14f, 0.17f);
    PxCapsuleGeometry armGeom(0.04f, 0.17f);
    PxCapsuleGeometry legGeom(0.05f, 0.22f);

    Part parts[] = {
        {"Head", PxVec3(0, 0.25f, 0), &headGeom, 5.0f},
        {"Body", PxVec3(0, -0.25f, 0), &bodyGeom, 30.0f},
        {"LArm", PxVec3(-0.30f, -0.12f, 0), &armGeom, 3.0f},
        {"RArm", PxVec3(0.30f, -0.12f, 0), &armGeom, 3.0f},
        {"LLeg", PxVec3(-0.12f, -0.86f, 0), &legGeom, 8.0f},
        {"RLeg", PxVec3(0.12f, -0.86f, 0), &legGeom, 8.0f},
    };

    PxRigidDynamic* actors[6] = {};
    for (int i = 0; i < 6; i++) {
        PxTransform tf(basePos + parts[i].offset);
        PxRigidDynamic* a = physics->createRigidDynamic(tf);
        a->attachShape(*physics->createShape(*parts[i].geom, *mat));
        a->setMass(parts[i].mass);
        a->setLinearVelocity(enemyVel);
        a->setLinearDamping(0.3f);
        a->setAngularDamping(0.5f);
        a->setName(parts[i].name);
        scene->addActor(*a);
        ragdollParts.push_back(a);
        actors[i] = a;
    }

    PxRigidDynamic* body = actors[1];
    PxRigidDynamic* head = actors[0];
    PxRigidDynamic* lArm = actors[2];
    PxRigidDynamic* rArm = actors[3];
    PxRigidDynamic* lLeg = actors[4];
    PxRigidDynamic* rLeg = actors[5];

    auto makeD6 = [&](PxRigidDynamic* parent, PxRigidDynamic* child,
                      const PxVec3& pLocal, const PxVec3& cLocal) -> PxD6Joint* {
        PxD6Joint* j = PxD6JointCreate(*physics, parent, PxTransform(pLocal), child, PxTransform(cLocal));
        j->setMotion(PxD6Axis::eSWING1, PxD6Motion::eLIMITED);
        j->setMotion(PxD6Axis::eSWING2, PxD6Motion::eLIMITED);
        j->setMotion(PxD6Axis::eTWIST,  PxD6Motion::eLIMITED);
        j->setSwingLimit(PxJointLimitCone(PxPi / 4, PxPi / 3));
        j->setTwistLimit(PxJointAngularLimitPair(-PxPi / 6, PxPi / 6));
        ragdollJoints.push_back(j);
        return j;
    };

    makeD6(body, head, PxVec3(0, 0.28f, 0), PxVec3(0, -0.12f, 0));
    makeD6(body, lArm, PxVec3(-0.20f, 0.20f, 0), PxVec3(0, 0.20f, 0));
    makeD6(body, rArm, PxVec3(0.20f, 0.20f, 0), PxVec3(0, 0.20f, 0));

    for (auto* leg : { lLeg, rLeg }) {
        float xOff = (leg == lLeg) ? -0.12f : 0.12f;
        PxD6Joint* legJ = PxD6JointCreate(*physics, body, PxTransform(PxVec3(xOff, -0.28f, 0)), leg, PxTransform(PxVec3(0, 0.28f, 0)));
        legJ->setMotion(PxD6Axis::eSWING1, PxD6Motion::eLIMITED);
        legJ->setMotion(PxD6Axis::eSWING2, PxD6Motion::eLIMITED);
        legJ->setMotion(PxD6Axis::eTWIST,  PxD6Motion::eLIMITED);
        legJ->setSwingLimit(PxJointLimitCone(PxPi / 6, PxPi / 6));
        legJ->setTwistLimit(PxJointAngularLimitPair(-PxPi / 8, PxPi / 8));
        ragdollJoints.push_back(legJ);
    }

    ragdollActive = true;
    printf("Ragdoll activated (6 parts + D6 joints with limits)\n");
}

void ShooterSimulation::clearRagdoll() {
    for (auto j : ragdollJoints) if (j) j->release();
    ragdollJoints.clear();
    for (auto a : ragdollParts) if (a) { scene->removeActor(*a); a->release(); }
    ragdollParts.clear();
    ragdollActive = false;
}

void ShooterSimulation::resetEnemy() {
    clearRagdoll();
    if (enemy) { scene->removeActor(*enemy); enemy->release(); enemy = nullptr; }
    createEnemy();
    printf("Enemy reset!\n");
}

void ShooterSimulation::updateAI(float dt) {
    if (!enemy || !enemyAlive || ragdollActive) return;

    PxVec3 ePos = enemy->getGlobalPose().p;
    ePos.y = 0;
    PxVec3 pPosFlat = playerPos;
    pPosFlat.y = 0;
    float distToPlayer = (ePos - pPosFlat).magnitude();

    if (distToPlayer < aiViewRadius) {
        PxVec3 bestCover(0, 0, 0);
        bool foundCover = false;
        float bestCoverDist = 1e9f;

        for (auto& obs : obstacles) {
            PxVec3 oc = obs.position;
            oc.y = 0;
            PxVec3 dirToPlayer = (pPosFlat - oc).getNormalized();
            PxVec3 coverSpot = oc + dirToPlayer * (obs.halfExtents.magnitude() + 1.0f);
            coverSpot.y = 0;

            float distToCover = (coverSpot - ePos).magnitude();
            if (distToCover > aiViewRadius) continue;
            if (distToCover >= bestCoverDist) continue;

            if (!lineOfSight(playerPos + PxVec3(0, 1.7f, 0), coverSpot + PxVec3(0, 1.0f, 0))) {
                if (lineOfSight(ePos + PxVec3(0, 1.0f, 0), coverSpot + PxVec3(0, 1.0f, 0))) {
                    bestCover = coverSpot;
                    bestCoverDist = distToCover;
                    foundCover = true;
                }
            }
        }

        if (foundCover) {
            PxVec3 moveDir = bestCover - ePos;
            moveDir.y = 0;
            if (moveDir.magnitude() > 0.3f) {
                moveDir.normalize();
                enemy->setLinearVelocity(moveDir * 4.0f);
            } else {
                enemy->setLinearVelocity(PxVec3(0, 0, 0));
            }
        } else {
            PxVec3 awayDir = ePos - pPosFlat;
            awayDir.y = 0;
            if (awayDir.magnitude() > 0.01f) {
                awayDir.normalize();
                enemy->setLinearVelocity(awayDir * 3.0f);
            }
        }
    } else {
        enemy->setLinearVelocity(PxVec3(0, 0, 0));
    }
}

void ShooterSimulation::update(float dt) {
    if (!scene) return;

    shootTimer -= dt;
    if (shootTimer < 0) shootTimer = 0;

    float moveSpeed = 6.0f * dt;
    PxVec3 forward = playerDir;
    forward.y = 0;
    if (forward.magnitude() > 0.001f) forward.normalize();
    PxVec3 right = forward.cross(PxVec3(0, 1, 0)).getNormalized();
    if (keys['w'] || keys['W']) playerPos += forward * moveSpeed;
    if (keys['s'] || keys['S']) playerPos -= forward * moveSpeed;
    if (keys['a'] || keys['A']) playerPos -= right * moveSpeed;
    if (keys['d'] || keys['D']) playerPos += right * moveSpeed;

    scene->simulate(dt);
    scene->fetchResults(true);

    for (auto it = bullets.begin(); it != bullets.end(); ) {
        it->lifetime -= dt;

        if (it->actor && enemyAlive && !ragdollActive) {
            PxVec3 bulletPos = it->actor->getGlobalPose().p;
            PxVec3 enemyPos = enemy->getGlobalPose().p;
            float dist = (bulletPos - enemyPos).magnitude();

            if (dist < 0.5f) {
                printf(">>> BULLET HIT ENEMY!\n");
                PxVec3 pushDir = (enemyPos - bulletPos).getNormalized();
                pushDir.y = PxMax(pushDir.y, 0.3f);
                enemy->setRigidDynamicLockFlags(PxRigidDynamicLockFlag::Enum(0));
                enemy->addForce(pushDir * 600.0f, PxForceMode::eIMPULSE);
                enemyAlive = false;
                createRagdoll();

                scene->removeActor(*it->actor);
                it->actor->release();
                it->actor = nullptr;
            }
        }

        if (it->actor && ragdollActive) {
            PxVec3 bulletPos = it->actor->getGlobalPose().p;
            PxVec3 bulletVel = it->actor->getLinearVelocity();
            float bestDist = 0.5f;
            PxRigidDynamic* hitPart = nullptr;
            for (auto* part : ragdollParts) {
                PxVec3 partPos = part->getGlobalPose().p;
                float d = (bulletPos - partPos).magnitude();
                if (d < bestDist) {
                    bestDist = d;
                    hitPart = part;
                }
            }
            if (hitPart) {
                PxVec3 pushDir = bulletVel.getNormalized();
                pushDir.y = PxMax(pushDir.y, 0.3f);
                pushDir.normalize();
                hitPart->addForce(pushDir * 200.0f, PxForceMode::eIMPULSE);

                scene->removeActor(*it->actor);
                it->actor->release();
                it->actor = nullptr;
            }
        }

        if (it->lifetime <= 0 || !it->actor) {
            if (it->actor) {
                scene->removeActor(*it->actor);
                it->actor->release();
            }
            it = bullets.erase(it);
        } else ++it;
    }

    for (auto& g : grenades) {
        if (!g.exploded) {
            g.timer += dt;
            if (g.timer >= grenadeDelay) explodeGrenade(g);
        }
    }
    for (auto it = grenades.begin(); it != grenades.end(); ) {
        if (it->exploded) it = grenades.erase(it);
        else ++it;
    }

    for (auto it = explosions.begin(); it != explosions.end(); ) {
        it->timer += dt;
        if (it->timer >= it->maxTime) it = explosions.erase(it);
        else ++it;
    }

    updateAI(dt);
}

void ShooterSimulation::addMouseLook(float dx, float dy) {
    const float sens = 0.003f;
    playerAngleH -= dx * sens;
    playerAngleV -= dy * sens;
    if (playerAngleV > PxPi / 2.5f) playerAngleV = PxPi / 2.5f;
    if (playerAngleV < -PxPi / 2.5f) playerAngleV = -PxPi / 2.5f;

    playerDir = PxVec3(
        sin(playerAngleH) * cos(playerAngleV),
        sin(playerAngleV),
        cos(playerAngleH) * cos(playerAngleV)
    ).getNormalized();
}