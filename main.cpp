#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <cmath>
#include <gl/gl.h>
#include <gl/glut.h>

double PI = 3.14159265358979, dt = 1.0 / 240;
int W = 1100, H = 700;
double laneHalf = 1.0, gutterW = 0.42, gutterD = 0.17;
double laneStart = 1.6, laneEnd = -16.4, pitEnd = -18.2, headZ = -14.0;
double ballR = 0.21, pinR = 0.118, pinGap = 0.57;
double bx, by, bz, bvx, bvz, spin, spinT, rollA, rollB;
int bGutter, bPit, bStop;
double px[10], pz[10], pvx[10], pvz[10], tilt[10], tiltV[10], dirX[10], dirZ[10], sink[10];
int down[10], gone[10];
int state, phase, mode = 1, menuMode = 1, frame, standing = 10, nextMove, best, newBest;
double startX, aim, power = 70, phaseT, settle, menuT;
char msg[32], tb[96];
int rolls[21], rollG[21], rollN, fst[10], fcnt[10], fs[10], cum[10];
double camE[3] = { 0, 2.95, 4.4 }, camT[3] = { 0, -0.05, -5.6 };
double holes[3][3] = { {-0.248, 0.961, 0.124}, {0.248, 0.961, 0.124}, {0, 0.9285, -0.3714} };
void InitGraphics(int argc, char* argv[]);
void SetTransformations();
void OnDisplay();
void OnTimer(int value);
void OnKeyPress(unsigned char key, int x, int y);
void OnSpecialKeyPress(int key, int x, int y);

int main(int argc, char* argv[]) {
    srand(time(0));
    InitGraphics(argc, argv);
    return 0;
}

double Clamp(double v, double lo, double hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

double Dist(double a, double b) {
    return sqrt(a * a + b * b);
}

double Rnd(double r) {
    return (rand() / (double)RAND_MAX * 2 - 1) * r;
}

void Score() {
    int i = 0, t = 0, chain = 1;
    for (int f = 0; f < 10; f++) {
        fs[f] = cum[f] = -1;
        fst[f] = i;
        fcnt[f] = 0;
        if (i >= rollN)
            continue;
        int a = rolls[i];
        if (f < 9) {
            fcnt[f] = (a == 10 || i + 1 >= rollN) ? 1 : 2;
            if (a == 10 && i + 2 < rollN)
                fs[f] = 10 + rolls[i + 1] + rolls[i + 2];
            else if (fcnt[f] == 2 && a + rolls[i + 1] == 10 && i + 2 < rollN)
                fs[f] = 10 + rolls[i + 2];
            else if (fcnt[f] == 2 && a + rolls[i + 1] < 10)
                fs[f] = a + rolls[i + 1];
        }
        else {
            fcnt[f] = rollN - i < 3 ? rollN - i : 3;
            int need = (a == 10 || (fcnt[f] > 1 && a + rolls[i + 1] == 10)) ? 3 : 2;
            if (fcnt[f] >= need)
                fs[f] = rolls[i] + rolls[i + 1] + (need == 3 ? rolls[i + 2] : 0);
        }
        i += fcnt[f];
    }
    for (int f = 0; f < 10; f++) {
        if (fs[f] < 0)
            chain = 0;
        if (chain)
            cum[f] = t += fs[f];
    }
}

int Total() {
    Score();
    int t = 0;
    for (int f = 0; f < 10; f++)
        if (cum[f] >= 0)
            t = cum[f];
    return t;
}

int Done(int f) {
    if (fcnt[f] == 0)
        return 0;
    int a = rolls[fst[f]];
    if (f < 9)
        return a == 10 || fcnt[f] == 2;
    return fcnt[f] == 3 || (fcnt[f] == 2 && a != 10 && a + rolls[fst[f] + 1] < 10);
}

char Sym(int f, int r) {
    int rack = 1, prev = 0;
    char c = '-';
    for (int k = 0; k <= r; k++) {
        int v = rolls[fst[f] + k];
        if (rack && v == 10) {
            c = 'X';
        }
        else if (!rack && prev + v == 10) {
            c = '/';
            rack = 1;
        }
        else {
            c = v == 0 ? '-' : (char)('0' + v);
            if (rack)
                prev = v;
            rack = !rack;
        }
    }
    return c;
}

int Standing() {
    int n = 0;
    for (int i = 0; i < 10; i++)
        if (!down[i] && !gone[i])
            n++;
    return n;
}

void ResetPins() {
    int n = 0;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c <= r; c++, n++) {
            px[n] = (c - r * 0.5) * pinGap + Rnd(0.012);
            pz[n] = headZ - r * pinGap * 0.866 + Rnd(0.012);
            pvx[n] = pvz[n] = tilt[n] = tiltV[n] = dirX[n] = sink[n] = 0;
            dirZ[n] = -1;
            down[n] = gone[n] = 0;
        }
    }
}

void PrepareRoll() {
    startX = (rand() % 31 - 15) * 0.04;
    power = 40 + 2 * (rand() % 21);
    aim = 0;
    bx = startX;
    by = ballR;
    bz = bvx = bvz = spin = spinT = rollB = 0;
    rollA = 43;
    bGutter = bPit = bStop = 0;
    phase = 0;
    phaseT = settle = 0;
    msg[0] = 0;
    standing = Standing();
}

void RestartGame() {
    rollN = frame = newBest = 0;
    state = 1;
    Score();
    ResetPins();
    PrepareRoll();
    camE[0] = camT[0] = 0;
    camE[1] = 2.95;
    camE[2] = 4.4;
    camT[1] = -0.05;
    camT[2] = -5.6;
}

void Launch() {
    if (state != 1 || phase != 0)
        return;
    double v = 4.6 + power * 0.134, err = 0.32 + 0.65 * (power > 60 ? power - 60 : 0) / 40;
    double a = (aim + Rnd(err)) * PI / 180;
    bvx = v * sin(a);
    bvz = -v * cos(a);
    phase = 1;
    phaseT = settle = 0;
}

void UpdateBall() {
    if (bStop)
        return;
    double v = Dist(bvx, bvz);
    spin += (spinT - spin) * (dt * 6 < 1 ? dt * 6 : 1);
    if (!bGutter && v >= 1)
        bvx += spin * 2.6 * (0.45 + 0.55 * Clamp(-bz / 8, 0, 1)) * dt;
    if (mode == 2 && !bGutter && !bPit && v > 1)
        bvx += 0.65 * dt;
    v = Dist(bvx, bvz);
    if (v > 0.0001) {
        double s = v - (1.15 + 0.025 * v) * dt;
        if (bGutter && s < 4)
            s = 4;
        if (s < 0)
            s = 0;
        bvx *= s / v;
        bvz *= s / v;
        v = s;
    }
    double ox = bx, oz = bz;
    bx += bvx * dt;
    bz += bvz * dt;
    if (!bGutter && !bPit && fabs(bx) > laneHalf && bz > laneEnd) {
        bGutter = 1;
        bvz = -(fabs(bvz) > 4 ? fabs(bvz) : 4);
        bvx = 0;
    }
    if (bGutter) {
        double k = dt * 12 < 1 ? dt * 12 : 1;
        bx += ((bx > 0 ? 1 : -1) * (laneHalf + gutterW / 2) - bx) * k;
        by += (ballR - gutterD - by) * k;
    }
    if (bz < laneEnd)
        bPit = 1;
    if (bPit) {
        by -= 2.2 * dt;
        if (bz < pitEnd + ballR || by < -0.7)
            bStop = 1;
    }
    rollA += (bz - oz) / ballR * 180 / PI;
    rollB -= (bx - ox) / ballR * 180 / PI;
    if (!bPit && v < 0.2)
        bStop = 1;
    if (bStop)
        bvx = bvz = 0;
}

void Fall(int i, double dx, double dz, double impact) {
    double l = Dist(dx, dz);
    if (l < 0.0001)
        return;
    down[i] = 1;
    dirX[i] = dx / l;
    dirZ[i] = dz / l;
    tiltV[i] = Clamp(impact * 75, 100, 520);
}

void UpdatePins() {
    for (int i = 0; i < 10; i++) {
        if (gone[i])
            continue;
        if (down[i] && tilt[i] < 90) {
            tiltV[i] += 520 * (0.15 + sin(tilt[i] * PI / 180)) * dt;
            tilt[i] = tilt[i] + tiltV[i] * dt > 90 ? 90 : tilt[i] + tiltV[i] * dt;
        }
        double v = Dist(pvx[i], pvz[i]);
        if (v > 0.0001) {
            double s = (v > 11 ? 11 : v) - (down[i] ? 3.6 + 1.5 * v : 7) * dt;
            if (s < 0)
                s = 0;
            pvx[i] *= s / v;
            pvz[i] *= s / v;
        }
        px[i] += pvx[i] * dt;
        pz[i] += pvz[i] * dt;
        double wall = laneHalf + gutterW - pinR;
        if (fabs(px[i]) > wall) {
            px[i] = px[i] > 0 ? wall : -wall;
            pvx[i] *= -0.5;
        }
        if (fabs(px[i]) > laneHalf + pinR * 0.3) {
            if (!down[i])
                Fall(i, px[i], 0, 2);
            if (sink[i] < gutterD)
                sink[i] = sink[i] + 1.2 * dt > gutterD ? gutterD : sink[i] + 1.2 * dt;
        }
        if (pz[i] < laneEnd) {
            if (!down[i])
                Fall(i, 0, -1, 2);
            sink[i] += 2 * dt;
        }
        if (pz[i] < pitEnd || sink[i] > 0.7)
            gone[i] = 1;
    }
}

double Cx(int i) {
    return px[i] + dirX[i] * 0.287 * sin(tilt[i] * PI / 180);
}

double Cz(int i) {
    return pz[i] + dirZ[i] * 0.287 * sin(tilt[i] * PI / 180);
}

void Collide() {
    for (int i = 0; i < 10; i++) {
        if (gone[i] || sink[i] > 0.05)
            continue;
        double dx = Cx(i) - bx, dz = Cz(i) - bz, d = Dist(dx, dz), nx = 0, nz = -1;
        if (!bGutter && !bPit && !bStop && d < ballR + pinR) {
            if (d > 0.0001) {
                nx = dx / d;
                nz = dz / d;
            }
            px[i] += nx * (ballR + pinR - d);
            pz[i] += nz * (ballR + pinR - d);
            double ap = (bvx - pvx[i]) * nx + (bvz - pvz[i]) * nz;
            if (ap > 0) {
                double imp = 1.72 * ap / (1 / 4.6 + 1);
                bvx -= imp * nx / 4.6;
                bvz -= imp * nz / 4.6;
                pvx[i] += imp * nx;
                pvz[i] += imp * nz;
                double s = Dist(pvx[i], pvz[i]);
                if (!down[i] && s > 0.55)
                    Fall(i, pvx[i], pvz[i], s);
            }
        }
        for (int j = i + 1; j < 10; j++) {
            if (gone[j])
                continue;
            dx = Cx(j) - Cx(i);
            dz = Cz(j) - Cz(i);
            d = Dist(dx, dz);
            double m = 2 * pinR + 0.17 * (sin(tilt[i] * PI / 180) + sin(tilt[j] * PI / 180));
            if (d >= m)
                continue;
            nx = 1;
            nz = 0;
            if (d > 0.0001) {
                nx = dx / d;
                nz = dz / d;
            }
            px[i] -= nx * (m - d) / 2;
            pz[i] -= nz * (m - d) / 2;
            px[j] += nx * (m - d) / 2;
            pz[j] += nz * (m - d) / 2;
            double ap = (pvx[i] - pvx[j]) * nx + (pvz[i] - pvz[j]) * nz;
            if (ap <= 0)
                continue;
            pvx[i] -= 0.7 * ap * nx;
            pvz[i] -= 0.7 * ap * nz;
            pvx[j] += 0.7 * ap * nx;
            pvz[j] += 0.7 * ap * nz;
            if (!down[i] && 0.7 * ap > 0.55)
                Fall(i, -nx, -nz, 0.7 * ap);
            if (!down[j] && 0.7 * ap > 0.55)
                Fall(j, nx, nz, 0.7 * ap);
        }
    }
}

int AtRest() {
    for (int i = 0; i < 10; i++) {
        if (gone[i])
            continue;
        if (pvx[i] * pvx[i] + pvz[i] * pvz[i] > 0.01 || (down[i] && tilt[i] < 90) ||
            pz[i] < laneEnd)
            return 0;
    }
    return 1;
}

void Finish() {
    int k = standing - Standing();
    if (k < 0)
        k = 0;
    rolls[rollN] = k;
    rollG[rollN++] = bGutter && k == 0;
    Score();
    char c = Sym(frame, fcnt[frame] - 1);
    if (c == 'X')
        sprintf(msg, "STRIKE!");
    else if (c == '/')
        sprintf(msg, "SPARE!");
    else if (bGutter && k == 0)
        sprintf(msg, "GUTTER BALL");
    else if (k == 0)
        sprintf(msg, "MISS");
    else
        sprintf(msg, k == 1 ? "1 PIN" : "%d PINS", k);
    if (Done(frame))
        nextMove = frame == 9 ? 3 : 2;
    else
        nextMove = Standing() == 0 ? 1 : 0;
    phase = 2;
    phaseT = 0;
}

void Advance() {
    if (nextMove == 3) {
        state = 3;
        if (Total() > best) {
            best = Total();
            newBest = 1;
        }
        return;
    }
    if (nextMove == 2)
        frame++;
    if (nextMove >= 1)
        ResetPins();
    else
        for (int i = 0; i < 10; i++) {
            if (down[i])
                gone[i] = 1;
            pvx[i] = pvz[i] = 0;
        }
    PrepareRoll();
}

void UpdateGame() {
    menuT += dt;
    if (state != 1)
        return;
    if (phase == 0) {
        bx = startX;
    }
    else {
        if (phase == 1)
            UpdateBall();
        UpdatePins();
        Collide();
        phaseT += dt;
        if (phase == 1) {
            settle = (bStop && AtRest()) ? settle + dt : 0;
            if (settle > 0.7 || phaseT > 20)
                Finish();
        }
        else if (phaseT > 2) {
            Advance();
        }
    }
    double ez = bz + 4.4 > headZ + 4.8 ? bz + 4.4 : headZ + 4.8;
    camE[2] += (ez - camE[2]) * 0.02;
    camT[2] += (ez - 10 - camT[2]) * 0.02;
}

void Box(double x, double y, double z, double sx, double sy, double sz) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);
    glutSolidCube(1);
    glPopMatrix();
}

void Part(double x, double y, double z, double sx, double sy, double sz) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);
    glutSolidSphere(1, 20, 14);
    glPopMatrix();
}

void Floor(double xa, double xb, double za, double zb, double y) {
    glNormal3f(0, 1, 0);
    glBegin(GL_QUADS);
    glVertex3f(xa, y, za);
    glVertex3f(xb, y, za);
    glVertex3f(xb, y, zb);
    glVertex3f(xa, y, zb);
    glEnd();
}

void DrawLane() {
    glColor3f(0.3, 0.17, 0.08);
    Floor(-laneHalf, laneHalf, laneStart, laneEnd, -0.004);
    for (int i = 0; i < 20; i++) {
        double t = 0.88 + 0.12 * ((i * 7) % 5) / 4.0;
        glColor3f(0.9 * t, 0.66 * t, 0.36 * t);
        Floor(-1 + i * 0.1 + 0.004, -1 + (i + 1) * 0.1 - 0.004, laneStart, laneEnd, 0);
    }
    glColor3f(0.24, 0.12, 0.06);
    for (int i = -3; i <= 3; i++) {
        Part(i * 0.25, 0.006, -5.6 + abs(i) * 0.32 - 0.2, 0.05, 0.002, 0.22);
    }
    glColor3f(0.12, 0.06, 0.04);
    Floor(-laneHalf, laneHalf, -0.55, -0.6, 0.007);
    for (int s = -1; s <= 1; s += 2) {
        glColor3f(0.05, 0.05, 0.06);
        Floor(s * laneHalf, s * (laneHalf + gutterW), laneStart, laneEnd, -gutterD);
        glColor3f(0.14, 0.14, 0.16);
        Box(s * laneHalf, -gutterD / 2, -7.4, 0.02, gutterD, 18);
        glColor3f(0.08, 0.13, 0.36);
        Box(s * (laneHalf + gutterW + 0.09), 0, -7.4, 0.18, 0.24, 18);
        glColor3f(0.72, 0.74, 0.8);
        Box(s * (laneHalf + gutterW + 0.015), 0.125, -7.4, 0.03, 0.03, 18);
    }
    glColor3f(0.07, 0.11, 0.3);
    Box(0, 1.52, laneEnd - 0.35, 3.3, 0.62, 0.15);
    glColor3f(0.75, 0.12, 0.12);
    Box(0, 1.2, laneEnd - 0.26, 3.3, 0.045, 0.02);
    glColor3f(0.92, 0.76, 0.15);
    Box(0, 1.84, laneEnd - 0.26, 3.3, 0.04, 0.02);
    glColor3f(0.03, 0.03, 0.035);
    Box(0, -0.9, -17.3, 2.84, 0.1, 1.8);
    Box(0, 0.2, pitEnd - 0.15, 3.2, 2.4, 0.2);
}

void DrawPin(int i) {
    double l = sin(tilt[i] * PI / 180);
    glPushMatrix();
    glTranslatef(px[i], pinR * 0.9 * l * l - sink[i], pz[i]);
    glRotatef(tilt[i], dirZ[i], 0, -dirX[i]);
    glColor3f(0.97, 0.97, 0.95);
    Part(0, 0.15, 0, 0.1, 0.15, 0.1);
    Part(0, 0.3, 0, 0.1, 0.12, 0.1);
    Part(0, 0.45, 0, 0.05, 0.13, 0.05);
    Part(0, 0.615, 0, 0.073, 0.088, 0.073);
    glColor3f(0.86, 0.05, 0.07);
    Part(0, 0.45, 0, 0.0545, 0.016, 0.0545);
    Part(0, 0.505, 0, 0.0505, 0.014, 0.0505);
    glPopMatrix();
}

void DrawScene() {
    glPushMatrix();
    if (mode == 2)
        glRotatef(-3.5, 0, 0, 1);
    DrawLane();
    glColor3f(0.5, 0.34, 0.17);
    for (int i = 0; i < 10; i++)
        if (!gone[i] && !down[i])
            Part(px[i] + 0.02, 0.006, pz[i] + 0.02, pinR * 1.2, 0.002, pinR * 1.2);
    if (!bGutter && !bPit)
        Part(bx + 0.05, 0.006, bz + 0.02, ballR * 1.15, 0.002, ballR * 1.15);
    if (phase == 0) {
        glPushMatrix();
        glTranslatef(startX, 0.012, 0);
        glRotatef(-aim, 0, 1, 0);
        glColor3f(1, 1, 1);
        Floor(-0.018, 0.018, -0.3, -(2.6 + power * 0.016), 0);
        glBegin(GL_TRIANGLES);
        glVertex3f(-0.095, 0, -(2.6 + power * 0.016));
        glVertex3f(0.095, 0, -(2.6 + power * 0.016));
        glVertex3f(0, 0, -(2.94 + power * 0.016));
        glEnd();
        glPopMatrix();
    }
    for (int i = 0; i < 10; i++)
        if (!gone[i])
            DrawPin(i);
    if (!(bStop && bPit)) {
        glPushMatrix();
        glTranslatef(bx, by, bz);
        glRotatef(rollB, 0, 0, 1);
        glRotatef(rollA, 1, 0, 0);
        glColor3f(0.05, 0.07, 0.26);
        glutSolidSphere(ballR, 32, 24);
        glColor3f(0, 0, 0.02);
        for (int h = 0; h < 3; h++) {
            glPushMatrix();
            glTranslatef(holes[h][0] * ballR, holes[h][1] * ballR, holes[h][2] * ballR);
            glutSolidSphere(ballR * 0.13, 10, 8);
            glPopMatrix();
        }
        glPopMatrix();
    }
    glPopMatrix();
}

double TW(const char* t, double s) {
    double w = 0;
    for (int i = 0; t[i]; i++)
        w += glutStrokeWidth(GLUT_STROKE_ROMAN, t[i]);
    return w * s * 5 / 119.05;
}

void Text(double x, double y, double s, const char* t) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glLineWidth(Clamp(s * 0.5, 1.6, 6));
    glPushMatrix();
    glTranslated(x, y, 0);
    glScaled(s * 5 / 119.05, s * 5 / 119.05, 1);
    for (int i = 0; t[i]; i++)
        glutStrokeCharacter(GLUT_STROKE_ROMAN, t[i]);
    glPopMatrix();
    glDisable(GL_LINE_SMOOTH);
    glDisable(GL_BLEND);
}

void TextC(double cx, double y, double s, const char* t) {
    Text(cx - TW(t, s) / 2, y, s, t);
}

void Rect(double x, double y, double w, double h) {
    glRectd(x, y, x + w, y + h);
}

void Panel(double x, double y, double w, double h) {
    glColor3f(0.22, 0.3, 0.62);
    Rect(x, y, w, h);
    glColor3f(0.035, 0.05, 0.13);
    Rect(x + 2, y + 2, w - 4, h - 4);
}

void DrawScoreboard() {
    Score();
    double bw = 66 + 86 * 9 + 130 + 88, left = (W - bw) / 2, top = H - 52, x;
    glColor3f(0.9, 0.91, 0.94);
    Rect(left, top - 106, bw, 106);
    glColor3f(0.06, 0.1, 0.3);
    Rect(left, top - 22, bw, 22);
    Rect(left, top - 106, 66, 106);
    glColor3f(0.85, 0.88, 1);
    TextC(left + 33, top - 44, 3, "ROLLS");
    TextC(left + 33, top - 72, 3, "FRAME");
    TextC(left + 33, top - 99, 3, "TOTAL");
    x = left + 66;
    for (int f = 0; f < 10; f++) {
        double w = f == 9 ? 130 : 86, box = w / (f == 9 ? 3 : 2);
        if (f == frame && state != 3) {
            glColor3f(1, 0.93, 0.62);
            Rect(x, top - 106, w, 84);
            glColor3f(0.93, 0.76, 0.1);
            Rect(x, top - 22, w, 22);
        }
        glColor3f(f == frame && state != 3 ? 0.05 : 1, f == frame && state != 3 ? 0.07 : 1,
            f == frame && state != 3 ? 0.2 : 1);
        sprintf(tb, "%d", f + 1);
        TextC(x + w / 2, top - 19, 3, tb);
        for (int b = 0; b < (f == 9 ? 3 : 2); b++) {
            glColor3f(0.4, 0.44, 0.58);
            Rect(x + box * b, top - 52, 1, 30);
            if (b < fcnt[f]) {
                char c = Sym(f, b), one[2] = { c, 0 };
                if (c == 'X')
                    glColor3f(0.8, 0.05, 0.08);
                else if (c == '/')
                    glColor3f(0.02, 0.45, 0.18);
                else
                    glColor3f(0.04, 0.06, 0.18);
                TextC(x + box * b + box / 2, top - 47, 4, one);
            }
        }
        glColor3f(0.3, 0.34, 0.5);
        if (fs[f] >= 0) {
            sprintf(tb, "%d", fs[f]);
            TextC(x + w / 2, top - 72, 3, tb);
        }
        glColor3f(0.04, 0.06, 0.22);
        if (cum[f] >= 0) {
            sprintf(tb, "%d", cum[f]);
            TextC(x + w / 2, top - 102, 4, tb);
        }
        glColor3f(0.2, 0.25, 0.45);
        Rect(x, top - 106, 1, 106);
        Rect(x, top - 52, w, 1);
        Rect(x, top - 78, w, 1);
        x += w;
    }
    glColor3f(1, 1, 1);
    TextC(x + 44, top - 19, 3, "SCORE");
    glColor3f(0.04, 0.06, 0.22);
    sprintf(tb, "%d", Total());
    TextC(x + 44, top - 78, 6, tb);
}

void Side(char* o, double v, const char* zero) {
    int a = (int)(fabs(v) * 100 + 0.5);
    if (a == 0)
        sprintf(o, "%s", zero);
    else
        sprintf(o, "%d %s", a, v < 0 ? "LEFT" : "RIGHT");
}

void DrawHud() {
    glColor3f(0.04, 0.07, 0.22);
    Rect(0, H - 164, W, 164);
    Rect(0, 0, W, 32);
    glColor3f(0.93, 0.76, 0.1);
    Rect(0, H - 164, W, 3);
    glColor3f(1, 1, 1);
    Text(22, H - 45, 5, "BOWLING 3D");
    int r = fcnt[frame] + (phase != 2 && state != 3);
    sprintf(tb, "FRAME %d/10   ROLL %d", frame + 1, r < 1 ? 1 : r);
    TextC(W / 2, H - 40, 4, tb);
    glColor3f(1, 0.86, 0.25);
    sprintf(tb, "BEST %d", best);
    Text(W - TW(tb, 4) - 22, H - 40, 4, tb);
    DrawScoreboard();
    Panel(14, 44, 262, 222);
    const char* lab[7] = { "SCORE", "PINS UP", "POWER", "AIM", "POSITION", "HOOK", "BEST" };
    char val[7][24];
    sprintf(val[0], "%d", Total());
    sprintf(val[1], "%d", Standing());
    sprintf(val[2], "%d%%", (int)power);
    if (fabs(aim) < 0.01)
        sprintf(val[3], "STRAIGHT");
    else
        sprintf(val[3], "%.2f %s", fabs(aim), aim < 0 ? "LEFT" : "RIGHT");
    Side(val[4], startX, "CENTER");
    Side(val[5], spinT, "NONE");
    sprintf(val[6], "%d", best);
    for (int i = 0; i < 7; i++) {
        glColor3f(0.6, 0.68, 0.92);
        Text(28, 240 - i * 25, 3, lab[i]);
        glColor3f(1, 1, 1);
        Text(146, 240 - i * 25, 3, val[i]);
    }
    glColor3f(1, 0.86, 0.25);
    Text(28, 58, 3, mode == 1 ? "MODE 1: STANDARD" : "MODE 2: SLOPED LANE");
    glColor3f(0.07, 0.07, 0.09);
    Rect(W - 86, 80, 34, 250);
    glColor3f(0.93, 0.82, 0.13);
    Rect(W - 82, 84, 26, 242 * power / 100);
    glColor3f(0.85, 0.87, 0.95);
    TextC(W - 69, 340, 3, "POWER");
    sprintf(tb, "%d%%", (int)power);
    TextC(W - 69, 58, 3, tb);
    glColor3f(0.78, 0.8, 0.88);
    if (phase == 0)
        TextC(W / 2, 9, 3,
            "LEFT/RIGHT MOVE  Q/E AIM  UP/DOWN POWER  A/D HOOK  SPACE ROLL  P PAUSE  R RESTART");
    else
        TextC(W / 2, 9, 3, "A/D ADD HOOK WHILE ROLLING   P PAUSE   R RESTART   M MENU   ESC EXIT");
    if (phase == 2 && state == 1) {
        Panel(W / 2 - TW(msg, 9) / 2 - 35, H - 290, TW(msg, 9) + 70, 100);
        glColor3f(1, 0.86, 0.18);
        TextC(W / 2, H - 264, 9, msg);
    }
}

void DrawMenu() {
    double cx = W / 2;
    glColor3f(0.04, 0.05, 0.11);
    Rect(0, 0, W, H);
    glColor3f(1, 1, 1);
    TextC(cx, H - 100, 14, "BOWLING 3D");
    glColor3f(0.93, 0.76, 0.1);
    Rect(cx - 270, H - 120, 540, 5);
    glColor3f(0.7, 0.75, 0.92);
    TextC(cx, H - 160, 4, "SELECT GAME MODE  KEYS 1 / 2");
    for (int i = 0; i < 2; i++) {
        double x = cx - 400 + i * 420;
        if (menuMode == i + 1)
            glColor3f(0.96, 0.8, 0.12);
        else
            glColor3f(0.35, 0.38, 0.5);
        Rect(x, H - 260, 380, 84);
        if (menuMode == i + 1)
            glColor3f(0.12, 0.2, 0.55);
        else
            glColor3f(0.07, 0.08, 0.14);
        Rect(x + 3, H - 257, 374, 78);
        glColor3f(1, 1, 1);
        TextC(x + 190, H - 212, 4, i == 0 ? "MODE 1: STANDARD" : "MODE 2: SLOPED LANE");
        glColor3f(0.72, 0.76, 0.9);
        TextC(x + 190, H - 244, 3,
            i == 0 ? "FLAT LANE  NORMAL MOVEMENT" : "TILTED LANE PUSHES THE BALL");
    }
    double p = 0.88 + 0.12 * sin(menuT * 4);
    glColor3f(0.96 * p, 0.8 * p, 0.12 * p);
    Rect(cx - 210, H - 345, 420, 56);
    glColor3f(0.04, 0.06, 0.2);
    TextC(cx, H - 327, 4, "START GAME  ENTER");
    Panel(cx - 340, H - 635, 680, 270);
    glColor3f(1, 0.86, 0.25);
    TextC(cx, H - 399, 4, "CONTROLS");
    const char* k[9] = { "LEFT/RIGHT", "Q / E", "UP / DOWN", "SPACE", "A / D", "P", "R", "M", "ESC" };
    const char* w[9] = { "MOVE THE BALL AND AIM", "ROTATE THROW DIRECTION", "POWER",
                        "ROLL THE BALL",         "HOOK LEFT / RIGHT",      "PAUSE / RESUME",
                        "RESTART THE GAME",      "BACK TO MENU",           "EXIT" };
    for (int i = 0; i < 9; i++) {
        glColor3f(1, 1, 1);
        Text(cx - 310, H - 431 - i * 24, 3, k[i]);
        glColor3f(0.7, 0.75, 0.92);
        Text(cx - 90, H - 431 - i * 24, 3, w[i]);
    }
    glColor3f(1, 0.86, 0.25);
    sprintf(tb, "BEST SCORE: %d", best);
    TextC(cx, 22, 4, tb);
}

void DrawPause() {
    Panel(W / 2 - 250, H / 2 - 110, 500, 160);
    glColor3f(1, 0.86, 0.18);
    TextC(W / 2, H / 2 - 20, 10, "PAUSED");
    glColor3f(0.85, 0.88, 1);
    TextC(W / 2, H / 2 - 85, 3, "P RESUME    R RESTART    M MENU");
}

void DrawGameOver() {
    int st = 0, sp = 0, gt = 0, kn = 0, t = Total();
    for (int f = 0; f < 10; f++)
        for (int b = 0; b < fcnt[f]; b++) {
            st += Sym(f, b) == 'X';
            sp += Sym(f, b) == '/';
        }
    for (int i = 0; i < rollN; i++) {
        gt += rollG[i];
        kn += rolls[i];
    }
    double top = H - 176;
    Panel(W / 2 - 270, 40, 540, top - 40);
    glColor3f(1, 0.86, 0.18);
    TextC(W / 2, top - 55, 6,
        newBest ? "YOU WIN! NEW BEST!" : (t >= 150 ? "YOU WIN!" : "GAME OVER"));
    glColor3f(1, 1, 1);
    sprintf(tb, "FINAL SCORE: %d", t);
    TextC(W / 2, top - 100, 5, tb);
    const char* lab[5] = { "STRIKES", "SPARES", "GUTTER BALLS", "PINS KNOCKED", "BEST SCORE" };
    int val[5] = { st, sp, gt, kn, best };
    for (int i = 0; i < 5; i++) {
        glColor3f(0.68, 0.74, 0.94);
        Text(W / 2 - 200, top - 148 - i * 26, 3, lab[i]);
        glColor3f(1, 1, 1);
        sprintf(tb, "%d", val[i]);
        Text(W / 2 + 120, top - 148 - i * 26, 3, tb);
    }
    glColor3f(0.96, 0.8, 0.12);
    Rect(W / 2 - 180, 90, 360, 56);
    glColor3f(0.04, 0.06, 0.2);
    TextC(W / 2, 108, 4, "PLAY AGAIN  ENTER");
    glColor3f(0.75, 0.78, 0.9);
    TextC(W / 2, 58, 3, "R RESTART    M MENU    ESC EXIT");
}

void SetTransformations() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(43, (double)W / H, 1.5, 80);
    glMatrixMode(GL_MODELVIEW);
}

void OnDisplay() {
    glClearColor(0.065, 0.067, 0.078, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (state != 0) {
        glEnable(GL_DEPTH_TEST);
        SetTransformations();
        glLoadIdentity();
        gluLookAt(camE[0], camE[1], camE[2], camT[0], camT[1], camT[2], 0, 1, 0);
        float lp[4] = { 0.3, 1, 0.6, 0 };
        glLightfv(GL_LIGHT0, GL_POSITION, lp);
        glEnable(GL_LIGHTING);
        DrawScene();
        glDisable(GL_LIGHTING);
    }
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, W, 0, H);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    if (state == 0)
        DrawMenu();
    else {
        DrawHud();
        if (state == 2)
            DrawPause();
        if (state == 3)
            DrawGameOver();
    }
    glutSwapBuffers();
}

void OnTimer(int value) {
    for (int i = 0; i < 4; i++)
        UpdateGame();
    glutPostRedisplay();
    glutTimerFunc(16, OnTimer, 0);
}

void OnKeyPress(unsigned char key, int x, int y) {
    if (key == 27)
        exit(0);
    if (state == 0) {
        if (key == '1' || key == '2')
            menuMode = mode = key - '0';
        if (key == 13 || key == ' ') {
            mode = menuMode;
            RestartGame();
        }
        return;
    }
    if (key == 'r' || key == 'R')
        RestartGame();
    else if (key == 'm' || key == 'M') {
        RestartGame();
        state = 0;
        menuMode = mode;
    }
    else if (state == 3) {
        if (key == 13)
            RestartGame();
    }
    else if (key == 'p' || key == 'P')
        state = state == 1 ? 2 : 1;
    else if (key == ' ')
        Launch();
    else if ((key == 'a' || key == 'A' || key == 'd' || key == 'D') && state == 1 && phase != 2 &&
        !bGutter)
        spinT = Clamp(spinT + (key == 'a' || key == 'A' ? -0.2 : 0.2), -1, 1);
    else if ((key == 'q' || key == 'Q' || key == 'e' || key == 'E') && state == 1 && phase == 0)
        aim = Clamp(aim + (key == 'q' || key == 'Q' ? -0.25 : 0.25), -7, 7);
}

void OnSpecialKeyPress(int key, int x, int y) {
    if (state == 0) {
        if (key == GLUT_KEY_LEFT)
            menuMode = mode = 1;
        if (key == GLUT_KEY_RIGHT)
            menuMode = mode = 2;
    }
    else if (state == 1 && phase == 0) {
        if (key == GLUT_KEY_LEFT)
            startX = Clamp(startX - 0.04, -0.874, 0.874);
        if (key == GLUT_KEY_RIGHT)
            startX = Clamp(startX + 0.04, -0.874, 0.874);
        if (key == GLUT_KEY_UP)
            power = Clamp(power + 2, 10, 100);
        if (key == GLUT_KEY_DOWN)
            power = Clamp(power - 2, 10, 100);
        bx = startX;
    }
}

void InitGraphics(int argc, char* argv[]) {
    float amb[4] = { 0.36, 0.36, 0.4, 1 }, dif[4] = { 0.6, 0.6, 0.58, 1 }, spc[4] = { 0.5, 0.5, 0.5, 1 };
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowPosition(100, 50);
    glutInitWindowSize(W, H);
    glutCreateWindow("BOWLING 3D");
    glEnable(GL_LIGHT0);
    glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
    glLightfv(GL_LIGHT0, GL_SPECULAR, spc);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spc);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 40);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, 1);
    glEnable(GL_NORMALIZE);
    glutDisplayFunc(OnDisplay);
    glutKeyboardFunc(OnKeyPress);
    glutSpecialFunc(OnSpecialKeyPress);
    RestartGame();
    state = 0;
    OnTimer(0);
    glutMainLoop();
}