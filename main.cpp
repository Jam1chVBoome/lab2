#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/freeglut.h>
#include <PxPhysicsAPI.h>
#include <cstdio>
#include <cmath>
#include "ShooterSimulation.h"

using namespace physx;

ShooterSimulation* sim = nullptr;
bool mouseCaptured = false;
bool shooting = false;
GLuint crateTex = 0;

void createCrateTexture() {
    const int S = 128;
    unsigned char data[S * S * 3];
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            int idx = (y * S + x) * 3;
            int bx = x * 4 / S;
            int by = y * 4 / S;
            bool border = (x % (S / 4) < 3) || (y % (S / 4) < 3);
            bool cross = (x >= S / 2 - 2 && x <= S / 2 + 1) || (y >= S / 2 - 2 && y <= S / 2 + 1);
            bool edge = (x < 3 || x >= S - 3 || y < 3 || y >= S - 3);
            int cell = (bx + by) % 2;
            if (edge || cross) {
                data[idx] = 55; data[idx + 1] = 30; data[idx + 2] = 12;
            } else if (border) {
                data[idx] = 90; data[idx + 1] = 55; data[idx + 2] = 20;
            } else if (cell == 0) {
                int v = 160 + ((x * 7 + y * 13) % 30);
                data[idx] = v; data[idx + 1] = v * 2 / 3; data[idx + 2] = v / 3;
            } else {
                int v = 140 + ((x * 11 + y * 7) % 25);
                data[idx] = v; data[idx + 1] = v * 2 / 3; data[idx + 2] = v / 3;
            }
        }
    }
    glGenTextures(1, &crateTex);
    glBindTexture(GL_TEXTURE_2D, crateTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, S, S, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
}

void drawBox(PxVec3 pos, PxVec3 he) {
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    float hx = he.x, hy = he.y, hz = he.z;

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, crateTex);
    glColor3f(1, 1, 1);

    glBegin(GL_QUADS);
    glNormal3f(0, 0, 1);
    glTexCoord2f(0, 0); glVertex3f(-hx, -hy, hz);
    glTexCoord2f(1, 0); glVertex3f(hx, -hy, hz);
    glTexCoord2f(1, 1); glVertex3f(hx, hy, hz);
    glTexCoord2f(0, 1); glVertex3f(-hx, hy, hz);

    glNormal3f(0, 0, -1);
    glTexCoord2f(1, 0); glVertex3f(-hx, -hy, -hz);
    glTexCoord2f(1, 1); glVertex3f(-hx, hy, -hz);
    glTexCoord2f(0, 1); glVertex3f(hx, hy, -hz);
    glTexCoord2f(0, 0); glVertex3f(hx, -hy, -hz);

    glNormal3f(0, 1, 0);
    glTexCoord2f(0, 0); glVertex3f(-hx, hy, hz);
    glTexCoord2f(1, 0); glVertex3f(hx, hy, hz);
    glTexCoord2f(1, 1); glVertex3f(hx, hy, -hz);
    glTexCoord2f(0, 1); glVertex3f(-hx, hy, -hz);

    glNormal3f(0, -1, 0);
    glTexCoord2f(0, 0); glVertex3f(-hx, -hy, -hz);
    glTexCoord2f(1, 0); glVertex3f(hx, -hy, -hz);
    glTexCoord2f(1, 1); glVertex3f(hx, -hy, hz);
    glTexCoord2f(0, 1); glVertex3f(-hx, -hy, hz);

    glNormal3f(1, 0, 0);
    glTexCoord2f(0, 0); glVertex3f(hx, -hy, hz);
    glTexCoord2f(1, 0); glVertex3f(hx, -hy, -hz);
    glTexCoord2f(1, 1); glVertex3f(hx, hy, -hz);
    glTexCoord2f(0, 1); glVertex3f(hx, hy, hz);

    glNormal3f(-1, 0, 0);
    glTexCoord2f(1, 0); glVertex3f(-hx, -hy, hz);
    glTexCoord2f(1, 1); glVertex3f(-hx, hy, hz);
    glTexCoord2f(0, 1); glVertex3f(-hx, hy, -hz);
    glTexCoord2f(0, 0); glVertex3f(-hx, -hy, -hz);
    glEnd();

    glDisable(GL_TEXTURE_2D);
    glPopMatrix();
}

void initGL() {
    glClearColor(0.45f, 0.65f, 0.95f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    GLfloat lp[] = { 30, 80, 30, 0 };
    glLightfv(GL_LIGHT0, GL_POSITION, lp);
    GLfloat amb[] = { 0.35f, 0.35f, 0.35f, 1 };
    glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
    GLfloat dif[] = { 0.85f, 0.85f, 0.85f, 1 };
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);

    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);
}

void drawGround() {
    glColor3f(0.3f, 0.55f, 0.2f);
    glBegin(GL_QUADS);
    glVertex3f(-50, 0, -50); glVertex3f(50, 0, -50);
    glVertex3f(50, 0, 50); glVertex3f(-50, 0, 50);
    glEnd();

    glDisable(GL_LIGHTING);
    glColor3f(0.28f, 0.48f, 0.18f);
    for (int i = -50; i <= 50; i += 5) {
        glBegin(GL_LINES);
        glVertex3f(-50, 0.01f, i); glVertex3f(50, 0.01f, i);
        glVertex3f(i, 0.01f, -50); glVertex3f(i, 0.01f, 50);
        glEnd();
    }
    glEnable(GL_LIGHTING);
}

void drawEllipsoidPart(float x, float y, float z, float sx, float sy, float sz, float r, float g, float b) {
    glColor3f(r, g, b);
    glPushMatrix();
    glTranslatef(x, y, z);
    GLUquadric* q = gluNewQuadric();
    glScalef(sx, sy, sz);
    gluSphere(q, 1.0f, 16, 12);
    glScalef(1, 1, 1);
    gluDeleteQuadric(q);
    glPopMatrix();
}

void drawEnemy() {
    if (sim->isRagdollActive()) {
        auto& parts = sim->getRagdollParts();
        float colors[][3] = {
            {0.95f, 0.78f, 0.62f},
            {0.35f, 0.3f, 0.28f},
            {0.35f, 0.3f, 0.28f},
            {0.35f, 0.3f, 0.28f},
            {0.2f, 0.22f, 0.25f},
            {0.2f, 0.22f, 0.25f}
        };
        float sizes[][3] = {
            {0.14f, 0.18f, 0.13f},
            {0.22f, 0.32f, 0.14f},
            {0.08f, 0.26f, 0.08f},
            {0.08f, 0.26f, 0.08f},
            {0.09f, 0.36f, 0.09f},
            {0.09f, 0.36f, 0.09f}
        };
        for (size_t i = 0; i < parts.size() && i < 6; i++) {
            PxTransform tf = parts[i]->getGlobalPose();
            glPushMatrix();
            glTranslatef(tf.p.x, tf.p.y, tf.p.z);
            float angle; PxVec3 axis;
            tf.q.toRadiansAndUnitAxis(angle, axis);
            glRotatef(angle * 180.0f / PxPi, axis.x, axis.y, axis.z);
            glColor3f(colors[i][0], colors[i][1], colors[i][2]);
            float* s = sizes[i];
            GLUquadric* q = gluNewQuadric();
            glScalef(s[0], s[1], s[2]);
            gluSphere(q, 1.0f, 16, 12);
            glScalef(1, 1, 1);
            gluDeleteQuadric(q);
            glPopMatrix();
        }
        return;
    }

    if (!sim->isEnemyAlive()) return;
    PxVec3 ePos = sim->getEnemyPos();
    float baseY = ePos.y - 1.3f;

    glPushMatrix();
    glTranslatef(ePos.x, baseY, ePos.z);

    PxVec3 toPlayer = sim->getPlayerPos() - ePos;
    float ang = atan2f(toPlayer.x, toPlayer.z) * 180.0f / 3.14159265f;
    glRotatef(ang, 0, 1, 0);

    drawEllipsoidPart(0, 1.55f, 0,    0.14f, 0.18f, 0.13f,  0.95f, 0.78f, 0.62f);
    drawEllipsoidPart(0, 1.05f, 0,    0.22f, 0.32f, 0.14f,  0.35f, 0.30f, 0.28f);
    drawEllipsoidPart(-0.30f, 1.18f, 0, 0.08f, 0.26f, 0.08f, 0.35f, 0.30f, 0.28f);
    drawEllipsoidPart(0.30f, 1.18f, 0,  0.08f, 0.26f, 0.08f, 0.35f, 0.30f, 0.28f);
    drawEllipsoidPart(-0.12f, 0.44f, 0, 0.09f, 0.36f, 0.09f, 0.20f, 0.22f, 0.25f);
    drawEllipsoidPart(0.12f, 0.44f, 0,  0.09f, 0.36f, 0.09f, 0.20f, 0.22f, 0.25f);

    glPopMatrix();
}

void drawBullets() {
    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 0.0f);
    for (auto& b : sim->getBullets()) {
        if (b.actor) {
            PxVec3 pos = b.actor->getGlobalPose().p;
            glPushMatrix();
            glTranslatef(pos.x, pos.y, pos.z);
            GLUquadric* q = gluNewQuadric();
            gluSphere(q, 0.01f, 8, 6);
            gluDeleteQuadric(q);
            glPopMatrix();
        }
    }
    glEnable(GL_LIGHTING);
}

void drawGrenades() {
    for (auto& g : sim->getGrenades()) {
        if (g.actor && !g.exploded) {
            PxVec3 p = g.actor->getGlobalPose().p;
            PxTransform tf = g.actor->getGlobalPose();

            glPushMatrix();
            glTranslatef(p.x, p.y, p.z);
            float angle; PxVec3 axis;
            tf.q.toRadiansAndUnitAxis(angle, axis);
            glRotatef(angle * 180.0f / PxPi, axis.x, axis.y, axis.z);

            GLUquadric* q = gluNewQuadric();

            //тело
            glColor3f(0.25f, 0.28f, 0.2f);
            glPushMatrix();
            glScalef(1.0f, 1.45f, 1.0f);
            gluSphere(q, 0.05f, 16, 12);
            glScalef(1, 1, 1);
            glPopMatrix();

            //палка
            glColor3f(0.75f, 0.75f, 0.75f);
            glPushMatrix();
            glRotatef(-90, 1, 0, 0);
            gluCylinder(q, 0.01f, 0.01f, 0.125f, 8, 1);
            glPopMatrix();

            //ручка
            glPushMatrix();
            glTranslatef(0.0f, 0.07f, 0);
            glRotatef(90, 0, 1, 0);
            gluCylinder(q, 0.006f, 0.006f, 0.05f, 8, 1);
            glPopMatrix();

            glPushMatrix();
            glTranslatef(0.05f, 0.07f, 0);
            glRotatef(90, 1, 0, 0);
            glRotatef(10, 0, 1, 0);
            gluCylinder(q, 0.006f, 0.006f, 0.1f, 8, 1);
            glPopMatrix();

            //насечка
            glDisable(GL_LIGHTING);
            glColor3f(0.15f, 0.16f, 0.12f);
            for (int row = 0; row < 8; row++) {
                float y = -0.07f + row * 0.018f;
                float r = 0.05f * sqrtf(1.0f - (y / 0.0725f) * (y / 0.0725f));
                if (r < 0.01f) continue;
                int segs = 10;
                glBegin(GL_LINES);
                for (int s = 0; s < segs; s++) {
                    float a1 = s * 2.0f * 3.14159265f / segs;
                    float a2 = a1 + 2.0f * 3.14159265f / segs;
                    glVertex3f(cosf(a1) * r, y, sinf(a1) * r);
                    glVertex3f(cosf(a2) * r, y, sinf(a2) * r);
                }
                glEnd();
            }
            for (int s = 0; s < 10; s++) {
                float a = s * 2.0f * 3.14159265f / 10;
                glBegin(GL_LINE_STRIP);
                for (int row = 0; row <= 8; row++) {
                    float y = -0.07f + row * 0.018f;
                    float r = 0.05f * sqrtf(1.0f - (y / 0.0725f) * (y / 0.0725f));
                    if (r < 0.01f) break;
                    glVertex3f(cosf(a) * r, y, sinf(a) * r);
                }
                glEnd();
            }
            glEnable(GL_LIGHTING);

            gluDeleteQuadric(q);
            glPopMatrix();
        }
    }
}

void drawExplosions() {
    glDisable(GL_LIGHTING);
    for (auto& fx : sim->getExplosions()) {
        float t = fx.timer / fx.maxTime;
        float radius = 1.2f + (1.0f - t*2) * 2.0f;
        float alpha = 1.0f - t;

        glColor4f(1.0f, 0.6f + (1.0f - t) * 0.3f, 0.1f * (1.0f - t), alpha);

        glPushMatrix();
        glTranslatef(fx.position.x, fx.position.y, fx.position.z);

        GLUquadric* q = gluNewQuadric();
        gluSphere(q, radius, 16, 16);
        gluDeleteQuadric(q);

        glColor4f(1.0f, 0.8f, 0.2f, alpha * 0.5f);
        if (radius > 0.5f) {
            GLUquadric* q2 = gluNewQuadric();
            gluSphere(q2, radius * 1.5f, 16, 16);
            gluDeleteQuadric(q2);
        }

        glPopMatrix();
    }
    glEnable(GL_LIGHTING);
}

void drawCrosshair() {
    int w = glutGet(GLUT_WINDOW_WIDTH);
    int h = glutGet(GLUT_WINDOW_HEIGHT);
    int cx = w / 2, cy = h / 2;

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glColor3f(0, 1, 0);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2i(cx, cy - 15); glVertex2i(cx, cy + 15);
    glVertex2i(cx - 15, cy); glVertex2i(cx + 15, cy);
    glEnd();

    glBegin(GL_LINE_LOOP);
    glVertex2i(cx - 5, cy - 5); glVertex2i(cx + 5, cy - 5);
    glVertex2i(cx + 5, cy + 5); glVertex2i(cx - 5, cy + 5);
    glEnd();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void drawHUD() {
    int w = glutGet(GLUT_WINDOW_WIDTH);
    int h = glutGet(GLUT_WINDOW_HEIGHT);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glColor3f(1, 1, 1);
    const char* txt = "WASD: Move | Mouse: Look | LMB: Shoot | G: Grenade | R: Reset Enemy | ESC: Exit";
    glRasterPos2i(10, h - 20);
    for (const char* p = txt; *p; p++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *p);

    if (sim->isRagdollActive()) {
        glColor3f(1, 0, 0);
        glRasterPos2i(w/2 - 100, h - 50);
        const char* dead = "ENEMY DOWN (R to reset)";
        for (const char* p = dead; *p; p++)
            glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *p);
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void display() {
    int w = glutGet(GLUT_WINDOW_WIDTH);
    int h = glutGet(GLUT_WINDOW_HEIGHT);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(70, (double)w / h, 0.1, 500);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    PxVec3 pp = sim->getPlayerPos();
    PxVec3 pd = sim->getPlayerDir();
    PxVec3 eye = pp + PxVec3(0, 1.7f, 0);
    PxVec3 target = eye + pd * 10;
    gluLookAt(eye.x, eye.y, eye.z, target.x, target.y, target.z, 0, 1, 0);

    drawGround();
    for (auto& o : sim->getObstacles())
        drawBox(o.position, o.halfExtents);

    drawEnemy();
    drawBullets();
    drawGrenades();
    drawExplosions();

    drawCrosshair();
    drawHUD();

    glutSwapBuffers();
}

void mouseMove(int x, int y) {
    static bool warpFlag = false;

    if (warpFlag) {
        warpFlag = false;
        return;
    }

    if (!mouseCaptured) {
        mouseCaptured = true;
        int cx = glutGet(GLUT_WINDOW_WIDTH) / 2;
        int cy = glutGet(GLUT_WINDOW_HEIGHT) / 2;
        glutWarpPointer(cx, cy);
        warpFlag = true;
        return;
    }

    int w = glutGet(GLUT_WINDOW_WIDTH);
    int h = glutGet(GLUT_WINDOW_HEIGHT);
    int cx = w / 2, cy = h / 2;

    int dx = x - cx;
    int dy = y - cy;

    if (dx != 0 || dy != 0) {
        sim->addMouseLook((float)dx, (float)dy);
        glutWarpPointer(cx, cy);
        warpFlag = true;
    }
}

void mouseClick(int btn, int state, int x, int y) {
    if (btn == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        shooting = true;
        sim->shoot();
    } else if (btn == GLUT_LEFT_BUTTON && state == GLUT_UP) {
        shooting = false;
    }
}

void keyDown(unsigned char key, int x, int y) {
    if (key == 'g' || key == 'G') sim->throwGrenade();
    if (key == 'r' || key == 'R') sim->resetEnemy();
    if (key == 27) exit(0);
    sim->onKeyDown(key);
}

void keyUp(unsigned char key, int x, int y) {
    sim->onKeyUp(key);
}

void idle() {
    static int lt = 0;
    if (!lt) lt = glutGet(GLUT_ELAPSED_TIME);
    int ct = glutGet(GLUT_ELAPSED_TIME);
    float dt = (ct - lt) / 1000.0f;
    lt = ct;
    if (dt > 0 && dt < 0.1f) {
        sim->update(dt);
        if (shooting) sim->shoot();
    }
    glutPostRedisplay();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(1920, 1080);
    glutCreateWindow("Shooter - PhysX");

    ShowWindow(FindWindowA(NULL, "Shooter - PhysX"), SW_MAXIMIZE);

    initGL();
    createCrateTexture();

    sim = new ShooterSimulation();
    sim->init();

    glutDisplayFunc(display);
    glutIdleFunc(idle);
    glutKeyboardFunc(keyDown);
    glutKeyboardUpFunc(keyUp);
    glutMouseFunc(mouseClick);
    glutPassiveMotionFunc(mouseMove);
	glutMotionFunc(mouseMove);

    glutSetCursor(GLUT_CURSOR_NONE);
    glutWarpPointer(glutGet(GLUT_WINDOW_WIDTH) / 2, glutGet(GLUT_WINDOW_HEIGHT) / 2);

    HWND hwnd = FindWindowA(NULL, "Shooter - PhysX");
    ShowCursor(FALSE);

    glutMainLoop();

    delete sim;
    ShowCursor(TRUE);
    return 0;
}