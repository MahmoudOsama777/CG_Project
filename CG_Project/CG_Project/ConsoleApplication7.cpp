// Connect 4 - player (red) vs PC (yellow), PC plays randomly but takes a win when it can
#include "stdafx.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <gl/gl.h>
#include <gl/glut.h>

#define COLS 7
#define ROWS 6

int board[COLS][ROWS];      // 0 = empty, 1 = red (player), 2 = yellow (PC). board[col][row], row 0 = bottom
int turn = 1;               // whose turn
int selCol = 3;             // chosen column
int winner = 0;             // 0 = game running, 1 = red, 2 = yellow, 3 = draw
int score1 = 0, score2 = 0;

void InitGraphics(int argc, char *argv[]);
void SetTransformations();
void OnDisplay();
void OnSpecialKeyPress(int key, int x, int y);
void OnKeyPress(unsigned char key, int x, int y);
void NewGame();

int main(int argc, char* argv[]) {
    srand((unsigned)time(NULL));
    InitGraphics(argc, argv);
    return 0;
}

void InitGraphics(int argc, char *argv[]) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowPosition(100, 50);
    glutInitWindowSize(560, 640);
    glutCreateWindow("Connect Four");
    glutDisplayFunc(OnDisplay);
    glutSpecialFunc(OnSpecialKeyPress);
    glutKeyboardFunc(OnKeyPress);
    SetTransformations();
    NewGame();
    glutMainLoop();
}

void SetTransformations() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, 7, 0, 8);          // 1 unit = 1 cell, the board is 7 x 6
    glMatrixMode(GL_MODELVIEW);
}

// ---------------------------------------------------------------- game rules
// Does a disc of player p at (c, r) make four in a row ?
int CheckWin(int c, int r, int p) {
    int d[4][2] = { {1, 0}, {0, 1}, {1, 1}, {1, -1} };
    for (int k = 0; k < 4; k++) {
        int count = 1;
        for (int s = -1; s <= 1; s += 2) {
            int x = c + s * d[k][0], y = r + s * d[k][1];
            while (x >= 0 && x < COLS && y >= 0 && y < ROWS && board[x][y] == p) {
                count++;
                x += s * d[k][0];
                y += s * d[k][1];
            }
        }
        if (count >= 4) return 1;
    }
    return 0;
}

int LowestEmpty(int c) {             // row where a disc would land, -1 if the column is full
    for (int r = 0; r < ROWS; r++)
        if (board[c][r] == 0) return r;
    return -1;
}

void ShowScore() {
    char title[80];
    sprintf_s(title, sizeof(title), "Connect Four - You %d : %d PC", score1, score2);
    glutSetWindowTitle(title);
}

void Drop(int c) {
    if (winner != 0) return;
    int r = LowestEmpty(c);
    if (r < 0) return;                           // a full column cannot be chosen
    board[c][r] = turn;
    if (CheckWin(c, r, turn)) {
        winner = turn;
        if (turn == 1) score1++; else score2++;
        ShowScore();
    } else {
        int full = 1;
        for (int i = 0; i < COLS; i++)
            if (LowestEmpty(i) >= 0) full = 0;
        if (full) winner = 3;                    // full board, no winner = draw
        else turn = 3 - turn;
    }
}

// ---------------------------------------------------------------- computer
int RandomColumn() {                             // random column that is not full
    int free_cols[COLS], n = 0;
    for (int c = 0; c < COLS; c++)
        if (LowestEmpty(c) >= 0) free_cols[n++] = c;
    return free_cols[rand() % n];
}

// column where the PC (yellow) wins immediately, -1 if none
int WinningColumn() {
    for (int c = 0; c < COLS; c++) {
        int r = LowestEmpty(c);
        if (r >= 0 && CheckWin(c, r, 2)) return c;
    }
    return -1;
}

void ComputerMove() {
    int c = WinningColumn();                     // win if it can
    if (c >= 0) { Drop(c); return; }
    Drop(RandomColumn());                        // otherwise totally random
}

void NewGame() {
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++) board[c][r] = 0;
    turn = 1; winner = 0; selCol = 3;
    ShowScore();
}

// ---------------------------------------------------------------- drawing
void DrawCircle(float x, float y, float radius) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= 40; i++) {
        float a = 2 * 3.14159f * i / 40;
        glVertex2f(x + radius * cos(a), y + radius * sin(a));
    }
    glEnd();
}

void SetColor(int p) {
    if (p == 1) glColor3f(0.9f, 0.2f, 0.2f);        // red
    else if (p == 2) glColor3f(1.0f, 0.85f, 0.1f);  // yellow
    else glColor3f(0.05f, 0.08f, 0.3f);             // empty hole
}

void Print(float x, float y, const char* s) {
    glRasterPos2f(x, y);
    for (; *s; s++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *s);
}

void OnDisplay() {
    char text[80];
    glClearColor(0.1f, 0.1f, 0.25f, 1);              // dark background
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    glColor3f(0.1f, 0.3f, 0.9f);                     // blue board
    glBegin(GL_QUADS);
    glVertex2f(0, 0); glVertex2f(7, 0); glVertex2f(7, 6); glVertex2f(0, 6);
    glEnd();

    for (int c = 0; c < COLS; c++)                   // round holes / discs
        for (int r = 0; r < ROWS; r++) {
            SetColor(board[c][r]);
            DrawCircle(c + 0.5f, r + 0.5f, 0.42f);
        }

    if (winner == 0) {                               // disc hovering above the chosen column
        SetColor(1);
        DrawCircle(selCol + 0.5f, 6.5f, 0.42f);
    }

    glColor3f(1, 1, 1);                              // top of the screen: status and score
    if (winner == 0) sprintf_s(text, sizeof(text), "YOUR TURN");
    else if (winner == 3) sprintf_s(text, sizeof(text), "DRAW - press R");
    else sprintf_s(text, sizeof(text), "%s - press R", winner == 1 ? "YOU WIN" : "PC WINS");
    Print(0.2f, 7.45f, text);
    sprintf_s(text, sizeof(text), "YOU %d   PC %d", score1, score2);
    Print(3.2f, 7.45f, text);

    glutSwapBuffers();
}

// ---------------------------------------------------------------- keyboard
void PlayerDrop() {
    if (winner != 0 || turn != 1) return;
    if (LowestEmpty(selCol) < 0) return;
    Drop(selCol);
    if (winner == 0 && turn == 2) ComputerMove();
}

void OnSpecialKeyPress(int key, int x, int y) {
    switch (key) {
    case GLUT_KEY_LEFT:  if (selCol > 0) selCol--; break;
    case GLUT_KEY_RIGHT: if (selCol < COLS - 1) selCol++; break;
    case GLUT_KEY_DOWN:  PlayerDrop(); break;
    }
    glutPostRedisplay();
}

void OnKeyPress(unsigned char key, int x, int y) {
    switch (key) {
    case ' ': PlayerDrop(); break;
    case 'r': case 'R': NewGame(); break;
    case 27: exit(0);
    }
    glutPostRedisplay();
}