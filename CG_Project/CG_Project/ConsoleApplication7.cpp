// Connect 4 - red vs yellow, classic or Pop Out, vs PC or two players, best-of-3 matches.
// The PC (yellow) plays randomly but takes a win when it can.
//
// Mouse: move = preview, left click = drop (or next game), right click = pop (Pop Out)
// Keys:  Left/Right choose column   Down or Space drop      Up pop (Pop Out)
//        Enter next game            R restart match         P pause
//        U undo      Y redo         W watch replay (Left/Right step through the moves)
//        S save      L load         M vs PC / two players   V classic / Pop Out
//        H show / hide the results screen                   Esc quit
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
#define WORLD_W 7.0f
#define WORLD_H 9.0f        // board 0..6, hovering disc 6..7, text 7..9
#define MAX_MOVES 1000      // a Pop Out game this long is called a draw

#define FRAME_MS 16
#define GRAVITY  30.0f      // cells per second squared
#define BOUNCE   0.35f      // part of the speed kept after hitting
#define MIN_BOUNCE 1.5f     // slower than this = the disc stops
#define BLINK_MS 300
#define TURN_MS  15000      // time for one turn
#define RESULT_DELAY_MS 2500    // watch the blinking discs before the results screen
#define POPPER_WINS_TIE 1   // pop makes four for both: 1 = the player who popped wins, 0 = the opponent wins

#define SAVE_FILE "connect4.sav"
#define BEST_FILE "connect4.best"

// ---- the game is defined by the list of moves. move = column (drop) or COLS + column (pop)
int moves[MAX_MOVES];
int moveCount = 0;          // moves on the board now
int moveTotal = 0;          // including undone moves that can be redone

// ---- built from the move list
int board[COLS][ROWS];      // 0 = empty, 1 = red, 2 = yellow. board[col][row], row 0 = bottom
int winCells[COLS][ROWS];   // 1 = part of a winning four (these discs blink)
int turn = 1;               // whose turn
int winner = 0;             // winner of the position on screen: 0 = none, 1 = red, 2 = yellow, 3 = draw
int bothWon = 0;            // 1 = one pop made four in a row for both players
int result = 0;             // result of the current game (not changed by replay)

// ---- match
int twoPlayer = 0;          // 0 = vs computer, 1 = two players
int popOut = 0;             // 0 = classic rules, 1 = Pop Out variant
int prior1 = 0, prior2 = 0; // games won in this match, before the current game
int gameNo = 1;             // odd games: red starts, even games: yellow starts
int clean = 1;              // 0 after undo or load, such a game cannot set a best score
int best[2] = { 0, 0 };     // fewest turns used to win, [0] classic [1] Pop Out. 0 = none yet

// ---- screen state
int selCol = 3;             // chosen column
int paused = 0;
int replaying = 0, replayPos = 0;
int showResults = 1;
int turnMs = TURN_MS;       // time left in this turn
int gameMs = 0;             // playing time of this game
int overMs = 0;             // time since the game ended
int lastTick = 0;
char message[80] = "";
int messageMs = 0;
int winW = 560, winH = 720;
int viewX = 0, viewY = 0, viewW = 560, viewH = 720;

int falling = 0;            // 0 = nothing moving, 1 = dropped disc, 2 = column falling after a pop
int fallCol, fallRow;       // where the falling disc will end up
float fallY, fallV;         // height and speed (cells, cells per second). After a pop: height above the final place

void InitGraphics(int argc, char *argv[]);
void OnDisplay();
void OnReshape(int w, int h);
void OnSpecialKeyPress(int key, int x, int y);
void OnKeyPress(unsigned char key, int x, int y);
void OnMouseMove(int x, int y);
void OnMouseClick(int button, int state, int x, int y);
void OnTimer(int value);
void NewMatch();
void LoadBest();

int main(int argc, char* argv[]) {
    srand((unsigned)time(NULL));
    InitGraphics(argc, argv);
    return 0;
}

void InitGraphics(int argc, char *argv[]) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowPosition(100, 20);
    glutInitWindowSize(winW, winH);
    glutCreateWindow("Connect Four");
    glutDisplayFunc(OnDisplay);
    glutReshapeFunc(OnReshape);
    glutSpecialFunc(OnSpecialKeyPress);
    glutKeyboardFunc(OnKeyPress);
    glutPassiveMotionFunc(OnMouseMove);
    glutMotionFunc(OnMouseMove);
    glutMouseFunc(OnMouseClick);
    LoadBest();
    NewMatch();
    lastTick = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(FRAME_MS, OnTimer, 0);
    glutMainLoop();
}

// keep the cells square: the picture is centred, with empty bars if the window shape differs
void OnReshape(int w, int h) {
    winW = w; winH = h > 0 ? h : 1;
    viewW = winW; viewH = (int)(winW * WORLD_H / WORLD_W);
    if (viewH > winH) { viewH = winH; viewW = (int)(winH * WORLD_W / WORLD_H); }
    if (viewW < 1) viewW = 1;
    if (viewH < 1) viewH = 1;
    viewX = (winW - viewW) / 2;
    viewY = (winH - viewH) / 2;
    glViewport(viewX, viewY, viewW, viewH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WORLD_W, 0, WORLD_H);
    glMatrixMode(GL_MODELVIEW);
}

// mouse pixels (origin top left) to world coordinates (origin bottom left)
void WindowToWorld(int x, int y, float *wx, float *wy) {
    *wx = (x - viewX) * WORLD_W / viewW;
    *wy = (winH - y - viewY) * WORLD_H / viewH;
}

// ---------------------------------------------------------------- game rules
// Does a disc of player p at (c, r) make four in a row ?
// Checks horizontal, vertical and both diagonals. If mark is 1, the winning discs are saved in winCells
int CheckWin(int c, int r, int p, int mark) {
    int d[4][2] = { {1, 0}, {0, 1}, {1, 1}, {1, -1} };
    int won = 0;
    for (int k = 0; k < 4; k++) {
        int count = 1;
        int first = 0, last = 0;                 // ends of the line, in steps from (c, r)
        for (int s = -1; s <= 1; s += 2) {
            int x = c + s * d[k][0], y = r + s * d[k][1];
            while (x >= 0 && x < COLS && y >= 0 && y < ROWS && board[x][y] == p) {
                count++;
                if (s < 0) first--; else last++;
                x += s * d[k][0];
                y += s * d[k][1];
            }
        }
        if (count >= 4) {
            won = 1;
            if (mark)                            // one disc can complete more than one line
                for (int i = first; i <= last; i++)
                    winCells[c + i * d[k][0]][r + i * d[k][1]] = 1;
        }
    }
    return won;
}

int LowestEmpty(int c) {             // row where a disc would land, -1 if the column is full
    for (int r = 0; r < ROWS; r++)
        if (board[c][r] == 0) return r;
    return -1;
}

int CanPop(int c, int p) {           // a player may only pop their own disc from the bottom row
    return popOut && board[c][0] == p;
}

int IsLegal(int m, int p) {
    if (m < 0 || m >= 2 * COLS) return 0;
    return m < COLS ? LowestEmpty(m) >= 0 : CanPop(m - COLS, p);
}

int HasMove(int p) {
    for (int m = 0; m < 2 * COLS; m++)
        if (IsLegal(m, p)) return 1;
    return 0;
}

void RemoveBottom(int c) {           // every disc above moves down one row
    for (int r = 0; r < ROWS - 1; r++) board[c][r] = board[c][r + 1];
    board[c][ROWS - 1] = 0;
}

// Does player p have four in a row anywhere ? A pop moves many discs, so the whole board is checked
int HasFour(int p, int mark) {
    int won = 0;
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++)
            if (board[c][r] == p && CheckWin(c, r, p, mark)) won = 1;
    return won;
}

int Starter() { return gameNo % 2 == 1 ? 1 : 2; }
int PlayerAt(int k) { return k % 2 == 0 ? Starter() : 3 - Starter(); }    // who makes move number k

// put a legal move of player p on the board and set winner / bothWon
void ApplyMove(int m, int p) {
    if (m < COLS) {
        int r = LowestEmpty(m);
        board[m][r] = p;
        if (CheckWin(m, r, p, 1)) winner = p;
    } else {
        RemoveBottom(m - COLS);
        int mine = HasFour(p, 1);                // a pop can complete lines for either player
        int theirs = HasFour(3 - p, 1);
        bothWon = mine && theirs;
        if (bothWon) winner = POPPER_WINS_TIE ? p : 3 - p;
        else if (mine) winner = p;
        else if (theirs) winner = 3 - p;
    }
}

// build the position after the first n moves. returns 0 if the list contains an illegal move
int Rebuild(int n) {
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++) board[c][r] = winCells[c][r] = 0;
    winner = 0; bothWon = 0;
    for (int i = 0; i < n; i++) {
        if (winner != 0 || !IsLegal(moves[i], PlayerAt(i))) return 0;
        ApplyMove(moves[i], PlayerAt(i));
    }
    turn = PlayerAt(n);
    if (winner == 0 && (n >= MAX_MOVES || !HasMove(turn))) winner = 3;    // draw
    return 1;
}

// ---------------------------------------------------------------- match and best score
int Score(int p) { return (p == 1 ? prior1 : prior2) + (result == p ? 1 : 0); }
int MatchOver() { return Score(1) >= 2 || Score(2) >= 2; }      // best of 3, draws do not count

void ShowTitle() {
    char title[80];
    sprintf_s(title, sizeof(title), twoPlayer ? "Connect Four - Red %d : %d Yellow" : "Connect Four - You %d : %d PC",
              Score(1), Score(2));
    glutSetWindowTitle(title);
}

void Say(const char* s) {            // short message on the screen
    sprintf_s(message, sizeof(message), "%s", s);
    messageMs = 2500;
}

// the move list or the match changed: update the board and everything that depends on it
void Sync() {
    Rebuild(moveCount);
    result = winner;
    falling = 0;
    turnMs = TURN_MS;
    overMs = 0;
    showResults = 1;
    ShowTitle();
}

void LoadBest() {
    FILE *f;
    if (fopen_s(&f, BEST_FILE, "r") != 0) return;          // no file yet
    if (fscanf_s(f, "%d %d", &best[0], &best[1]) != 2 || best[0] < 0 || best[1] < 0) best[0] = best[1] = 0;
    fclose(f);
}

void UpdateBest() {                  // only a game won by a person, without undo or load
    if (!clean || (result != 1 && result != 2) || (!twoPlayer && result != 1)) return;
    int turns = 0;
    for (int i = 0; i < moveCount; i++)
        if (PlayerAt(i) == result) turns++;
    if (best[popOut] != 0 && turns >= best[popOut]) return;
    best[popOut] = turns;
    Say("New best score !");
    FILE *f;
    if (fopen_s(&f, BEST_FILE, "w") != 0) { Say("Could not write the best score file"); return; }
    fprintf(f, "%d %d\n", best[0], best[1]);
    fclose(f);
}

void NewGame() {                     // next game of the match
    moveCount = moveTotal = 0;
    clean = 1; gameMs = 0; selCol = 3; replaying = 0; paused = 0;
    Sync();
}

void NewMatch() {
    prior1 = prior2 = 0;
    gameNo = 1;
    NewGame();
}

void NextGame() {
    if (result == 0) return;
    if (MatchOver()) { NewMatch(); return; }
    prior1 = Score(1); prior2 = Score(2);
    gameNo++;
    NewGame();
}

// ---------------------------------------------------------------- moves
void StartMove(int m) {              // start the animation, the move counts when the discs land
    if (falling || replaying || paused || winner != 0 || !IsLegal(m, turn)) return;
    if (m < COLS) {
        fallCol = m; fallRow = LowestEmpty(m);
        fallY = 6.5f;
        falling = 1;
    } else {
        fallCol = m - COLS;
        RemoveBottom(fallCol);                   // only for the picture, Sync() rebuilds the board
        fallY = 1.0f;
        falling = 2;
    }
    fallV = 0;
}

void Land() {
    int m = falling == 1 ? fallCol : COLS + fallCol;
    moves[moveCount++] = m;
    moveTotal = moveCount;                       // a new move removes the redo list
    Sync();
    if (result != 0) UpdateBest();
}

int HumanTurn() { return twoPlayer || turn == 1; }

void PlayerMove(int m) {
    if (HumanTurn()) StartMove(m);
}

void RandomMove() {                  // any legal drop or pop
    int list[2 * COLS], n = 0;
    for (int m = 0; m < 2 * COLS; m++)
        if (IsLegal(m, turn)) list[n++] = m;
    if (n > 0) StartMove(list[rand() % n]);
}

// ---------------------------------------------------------------- computer
// move that wins immediately for the PC (yellow), -1 if none
int WinningMove() {
    int saved[COLS][ROWS];
    for (int m = 0; m < 2 * COLS; m++) {
        if (!IsLegal(m, 2)) continue;
        for (int c = 0; c < COLS; c++)
            for (int r = 0; r < ROWS; r++) saved[c][r] = board[c][r];
        int oldBoth = bothWon;
        ApplyMove(m, 2);                         // try it
        int win = winner == 2;
        for (int c = 0; c < COLS; c++)           // undo it
            for (int r = 0; r < ROWS; r++) { board[c][r] = saved[c][r]; winCells[c][r] = 0; }
        winner = 0; bothWon = oldBoth;
        if (win) return m;
    }
    return -1;
}

void ComputerMove() {
    int m = WinningMove();                       // win if it can
    if (m >= 0) StartMove(m);
    else RandomMove();                           // otherwise totally random
}

// ---------------------------------------------------------------- undo, redo, replay
// Against the PC, undo and redo stop only where it is your turn (your move + the PC's reply)
void Undo() {
    if (falling || replaying) return;
    for (int k = moveCount - 1; k >= 0; k--)
        if (twoPlayer || PlayerAt(k) == 1) {
            moveCount = k;
            clean = 0;
            Sync();
            return;
        }
    Say("Nothing to undo");
}

void Redo() {
    if (falling || replaying) return;
    if (moveCount >= moveTotal) { Say("Nothing to redo"); return; }
    do moveCount++;
    while (!twoPlayer && moveCount < moveTotal && PlayerAt(moveCount) != 1);
    Sync();
}

void ShowReplay(int pos) {
    if (pos < 0 || pos > moveCount) return;
    replayPos = pos;
    Rebuild(replayPos);
}

void ToggleReplay() {
    if (falling) return;
    if (!replaying) {
        if (moveCount == 0) { Say("No moves to replay yet"); return; }
        replaying = 1;
        ShowReplay(0);
    } else {
        replaying = 0;
        Rebuild(moveCount);                      // back to the game, the turn time is kept
    }
}

// ---------------------------------------------------------------- save / load
void SaveGame() {
    if (falling) return;
    FILE *f;
    if (fopen_s(&f, SAVE_FILE, "w") != 0) { Say("Save failed"); return; }
    fprintf(f, "C4SAVE 1\n%d %d %d %d %d\n%d\n", twoPlayer, popOut, gameNo, prior1, prior2, moveCount);
    for (int i = 0; i < moveCount; i++) fprintf(f, "%d ", moves[i]);
    fprintf(f, "\n");
    if (fclose(f) != 0) Say("Save failed");
    else Say("Game saved to " SAVE_FILE);
}

void LoadGame() {
    if (falling) return;
    FILE *f;
    if (fopen_s(&f, SAVE_FILE, "r") != 0) { Say("No saved game found"); return; }

    int version = 0, mode = 0, variant = 0, game = 0, p1 = 0, p2 = 0, n = 0;
    int list[MAX_MOVES];
    int ok = fscanf_s(f, " C4SAVE %d", &version) == 1 && version == 1
          && fscanf_s(f, "%d %d %d %d %d %d", &mode, &variant, &game, &p1, &p2, &n) == 6
          && (mode == 0 || mode == 1) && (variant == 0 || variant == 1)
          && game >= 1 && p1 >= 0 && p1 < 2 && p2 >= 0 && p2 < 2 && n >= 0 && n <= MAX_MOVES;
    for (int i = 0; ok && i < n; i++) ok = fscanf_s(f, "%d", &list[i]) == 1;
    fclose(f);
    if (!ok) { Say("The save file is damaged"); return; }

    // keep the current game, in case the moves in the file are not legal
    int oldMoves[MAX_MOVES], oldMode = twoPlayer, oldVariant = popOut, oldGame = gameNo;
    for (int i = 0; i < moveTotal; i++) oldMoves[i] = moves[i];
    twoPlayer = mode; popOut = variant; gameNo = game;
    for (int i = 0; i < n; i++) moves[i] = list[i];

    if (!Rebuild(n)) {
        twoPlayer = oldMode; popOut = oldVariant; gameNo = oldGame;
        for (int i = 0; i < moveTotal; i++) moves[i] = oldMoves[i];
        Rebuild(replaying ? replayPos : moveCount);
        Say("The save file is damaged");
        return;
    }
    prior1 = p1; prior2 = p2;
    moveCount = moveTotal = n;
    clean = 0; gameMs = 0; replaying = 0; paused = 0;
    Sync();
    Say("Game loaded");
}

// ---------------------------------------------------------------- timer
int ResultsVisible() {
    return result != 0 && !replaying && showResults && overMs >= RESULT_DELAY_MS;
}

void OnTimer(int value) {
    int now = glutGet(GLUT_ELAPSED_TIME);
    int dt = now - lastTick;                     // real time, the timer is not exact
    lastTick = now;
    if (dt > 100) dt = 100;                      // the window was dragged or stopped

    if (!paused) {
        if (messageMs > 0) messageMs -= dt;
        if (result != 0) overMs += dt;
        else if (!replaying) gameMs += dt;

        if (falling) {
            float t = dt / 1000.0f;
            float floorY = falling == 1 ? fallRow + 0.5f : 0;
            fallV -= GRAVITY * t;
            fallY += fallV * t;
            if (fallY <= floorY) {
                fallY = floorY;
                fallV = -fallV * BOUNCE;         // bounce back up
                if (fallV < MIN_BOUNCE) Land();
            }
        }
        else if (!replaying && winner == 0) {
            if (!HumanTurn()) ComputerMove();
            else {
                turnMs -= dt;
                if (turnMs <= 0) {               // too slow: a random move is played
                    Say("Time is up - random move");
                    RandomMove();
                }
            }
        }
    }
    glutPostRedisplay();
    glutTimerFunc(FRAME_MS, OnTimer, 0);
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

void DrawRing(float x, float y, float radius) {
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 40; i++) {
        float a = 2 * 3.14159f * i / 40;
        glVertex2f(x + radius * cos(a), y + radius * sin(a));
    }
    glEnd();
}

void DrawBox(float x1, float y1, float x2, float y2) {
    glBegin(GL_QUADS);
    glVertex2f(x1, y1); glVertex2f(x2, y1); glVertex2f(x2, y2); glVertex2f(x1, y2);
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

const char* Name(int p) {
    if (twoPlayer) return p == 1 ? "RED" : "YELLOW";
    return p == 1 ? "YOU" : "PC";
}

const char* WinText(int w) {
    if (w == 3) return "DRAW";
    if (twoPlayer) return w == 1 ? "RED WINS" : "YELLOW WINS";
    return w == 1 ? "YOU WIN" : "PC WINS";
}

void DrawBoard() {
    glColor3f(0.1f, 0.3f, 0.9f);                     // blue board
    DrawBox(0, 0, 7, 6);

    for (int c = 0; c < COLS; c++)                   // round holes / discs
        for (int r = 0; r < ROWS; r++) {
            int moving = falling == 2 && c == fallCol;   // these discs are drawn below
            SetColor(moving ? 0 : board[c][r]);
            if (winCells[c][r] && (glutGet(GLUT_ELAPSED_TIME) / BLINK_MS) % 2)
                glColor3f(1, 1, 1);              // blink: switch between white and the disc colour
            DrawCircle(c + 0.5f, r + 0.5f, 0.42f);
        }

    if (falling == 2)                                // column falling after a pop
        for (int r = 0; r < ROWS; r++)
            if (board[fallCol][r] != 0) {
                SetColor(board[fallCol][r]);
                DrawCircle(fallCol + 0.5f, r + 0.5f + fallY, 0.42f);
            }

    if (falling == 1) {                              // disc on its way down
        SetColor(turn);
        DrawCircle(fallCol + 0.5f, fallY, 0.42f);
    }
    else if (!falling && !replaying && winner == 0 && HumanTurn()) {     // preview
        SetColor(turn);
        DrawCircle(selCol + 0.5f, 6.5f, 0.42f);          // disc above the chosen column
        int r = LowestEmpty(selCol);
        if (r >= 0) DrawRing(selCol + 0.5f, r + 0.5f, 0.34f);   // where it will land
        if (CanPop(selCol, turn)) {                     // this bottom disc can be popped
            glColor3f(1, 1, 1);
            DrawRing(selCol + 0.5f, 0.5f, 0.42f);
        }
    }
}

void DrawStatus() {
    char text[100];
    glColor3f(1, 1, 1);
    sprintf_s(text, sizeof(text), "%s   %s   Game %d, best of 3", twoPlayer ? "TWO PLAYERS" : "VS PC",
              popOut ? "POP OUT" : "CLASSIC", gameNo);
    Print(0.2f, 8.6f, text);

    sprintf_s(text, sizeof(text), "%s %d  :  %d %s", Name(1), Score(1), Score(2), Name(2));
    Print(0.2f, 8.2f, text);
    if (best[popOut]) sprintf_s(text, sizeof(text), "Best win: %d turns", best[popOut]);
    else sprintf_s(text, sizeof(text), "Best win: none yet");
    Print(4.2f, 8.2f, text);

    if (replaying) {
        if (replayPos == 0) sprintf_s(text, sizeof(text), "REPLAY  0 / %d   Left/Right step, W exit", moveCount);
        else {
            int m = moves[replayPos - 1];
            sprintf_s(text, sizeof(text), "REPLAY  %d / %d : %s %s column %d", replayPos, moveCount,
                      Name(PlayerAt(replayPos - 1)), m < COLS ? "drop" : "pop", m % COLS + 1);
        }
    }
    else if (result != 0) sprintf_s(text, sizeof(text), "%s - Enter: %s, H: results", WinText(result),
                                    MatchOver() ? "new match" : "next game");
    else if (twoPlayer) sprintf_s(text, sizeof(text), "%s'S TURN", Name(turn));
    else sprintf_s(text, sizeof(text), "%s", turn == 1 ? "YOUR TURN" : "PC'S TURN");
    Print(0.2f, 7.8f, text);
    if (!replaying && result == 0 && HumanTurn()) {
        sprintf_s(text, sizeof(text), "Time: %d", (turnMs + 999) / 1000);
        if (turnMs <= 5000) glColor3f(1.0f, 0.4f, 0.4f);
        Print(5.6f, 7.8f, text);
    }

    glColor3f(0.7f, 0.7f, 0.8f);
    if (messageMs > 0) Print(0.2f, 7.4f, message);
    else if (bothWon) Print(0.2f, 7.4f, "That pop made four for both players");
    else Print(0.2f, 7.4f, "U undo  Y redo  W replay  S save  L load  P pause");
    Print(0.2f, 7.05f, "R restart match   M mode   V variant");
}

void DrawResults() {                                 // game over / win screen
    char text[100];
    int pops = 0;
    for (int i = 0; i < moveCount; i++)
        if (moves[i] >= COLS) pops++;

    glColor3f(0.08f, 0.08f, 0.18f);
    DrawBox(0.6f, 0.8f, 6.4f, 5.4f);

    if (result != 3) SetColor(result); else glColor3f(1, 1, 1);
    sprintf_s(text, sizeof(text), "%s%s", WinText(result), MatchOver() ? " THE MATCH !" : "");
    Print(1.0f, 4.8f, text);

    glColor3f(1, 1, 1);
    sprintf_s(text, sizeof(text), "Match score: %s %d  :  %d %s", Name(1), Score(1), Score(2), Name(2));
    Print(1.0f, 4.1f, text);
    sprintf_s(text, sizeof(text), "Game %d, %s started", gameNo, Name(Starter()));
    Print(1.0f, 3.6f, text);
    sprintf_s(text, sizeof(text), "Moves: %d   Pops: %d   Time: %d s", moveCount, pops, gameMs / 1000);
    Print(1.0f, 3.1f, text);
    if (best[popOut]) sprintf_s(text, sizeof(text), "Best win: %d turns", best[popOut]);
    else sprintf_s(text, sizeof(text), "Best win: none yet");
    Print(1.0f, 2.6f, text);
    Print(1.0f, 1.7f, MatchOver() ? "Enter or click: new match" : "Enter or click: next game");
    Print(1.0f, 1.2f, "H: see the board   W: watch replay");
}

void OnDisplay() {
    glClearColor(0.1f, 0.1f, 0.25f, 1);              // dark background
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    DrawBoard();
    DrawStatus();
    if (ResultsVisible()) DrawResults();
    if (paused) {                                    // the board is hidden while paused
        glColor3f(0.08f, 0.08f, 0.18f);
        DrawBox(0, 0, 7, 7);
        glColor3f(1, 1, 1);
        Print(2.3f, 3.2f, "PAUSED - press P");
    }
    glutSwapBuffers();
}

// ---------------------------------------------------------------- input
void OnSpecialKeyPress(int key, int x, int y) {
    if (paused) return;
    if (replaying) {
        if (key == GLUT_KEY_LEFT) ShowReplay(replayPos - 1);
        if (key == GLUT_KEY_RIGHT) ShowReplay(replayPos + 1);
    } else {
        switch (key) {
        case GLUT_KEY_LEFT:  if (selCol > 0) selCol--; break;
        case GLUT_KEY_RIGHT: if (selCol < COLS - 1) selCol++; break;
        case GLUT_KEY_DOWN:  PlayerMove(selCol); break;
        case GLUT_KEY_UP:    PlayerMove(COLS + selCol); break;
        }
    }
    glutPostRedisplay();
}

void OnKeyPress(unsigned char key, int x, int y) {
    if (key == 27) exit(0);
    if (key == 'p' || key == 'P') paused = !paused;
    else if (key == 'r' || key == 'R') NewMatch();
    else if (!paused) {
        switch (key) {
        case ' ': if (result != 0) NextGame(); else PlayerMove(selCol); break;
        case 13:  NextGame(); break;
        case 'u': case 'U': Undo(); break;
        case 'y': case 'Y': Redo(); break;
        case 'w': case 'W': ToggleReplay(); break;
        case 's': case 'S': SaveGame(); break;
        case 'l': case 'L': LoadGame(); break;
        case 'h': case 'H': showResults = !ResultsVisible(); overMs = RESULT_DELAY_MS; break;
        case 'm': case 'M': twoPlayer = !twoPlayer; NewMatch(); break;
        case 'v': case 'V': popOut = !popOut; NewMatch(); break;
        }
    }
    glutPostRedisplay();
}

// column under the mouse, -1 if outside the board
int MouseColumn(int x, int y) {
    float wx, wy;
    WindowToWorld(x, y, &wx, &wy);
    if (wx < 0 || wx >= COLS || wy < 0 || wy >= 7) return -1;
    return (int)wx;
}

void OnMouseMove(int x, int y) {
    int c = MouseColumn(x, y);
    if (c >= 0 && !paused && !replaying) selCol = c;
    glutPostRedisplay();
}

void OnMouseClick(int button, int state, int x, int y) {
    if (state != GLUT_DOWN || paused || replaying) return;
    int c = MouseColumn(x, y);
    if (result != 0) {
        if (button == GLUT_LEFT_BUTTON && ResultsVisible()) NextGame();
    }
    else if (c >= 0) {
        selCol = c;
        if (button == GLUT_LEFT_BUTTON) PlayerMove(c);
        else if (button == GLUT_RIGHT_BUTTON) PlayerMove(COLS + c);
    }
    glutPostRedisplay();
}