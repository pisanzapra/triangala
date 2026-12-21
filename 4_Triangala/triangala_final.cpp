// Triangala - 3 kisilik Mangala, son kurallar
// 1-6 P1 kuyu, 7 P1 hazine | 8-13 P2 kuyu, 14 P2 hazine | 15-20 P3 kuyu, 0 P3 hazine
// kurallar:
//  1) klasik dagitim (ilk tas ayni kuyuya, tek tas varsa yandakine)
//  2) ciftleme: son tas rakip kuyuyu cift yaparsa al
//  3) canli kuyu: bosalan elenmiyor, pas geciyor

#include <iostream>
#include <vector>
#include <algorithm>
#include <array>
#include <chrono>
#include <random>
#include <cmath>

using namespace std;

const int NUM_POS = 21;
const int STONES_PER_PIT = 4;

int ownStoreIdx(int player) {
    if (player == 1) return 7;
    if (player == 2) return 14;
    return 0; // player 3
}

int pitStart(int player) {
    if (player == 1) return 1;
    if (player == 2) return 8;
    return 15;
}

bool isOwnPit(int player, int idx) {
    int s = pitStart(player);
    return idx >= s && idx <= s + 5;
}

bool isStore(int idx) { 
    return idx == 0 || idx == 7 || idx == 14; 
}

int nextInRotation(int player) { 
    return (player % 3) + 1; 
}

bool isPlayerOut(const vector<int>& board, int player) {
    int s = pitStart(player);
    for (int i = s; i <= s + 5; ++i) if (board[i] > 0) return false;
    return true;
}

int totalPitStones(const vector<int>& board) {
    int total = 0;
    for (int i = 1; i < NUM_POS; ++i) if (!isStore(i)) total += board[i];
    return total;
}

struct MoveResult { int nextPlayer; bool gameOver; };

MoveResult applyMove(vector<int>& board, int player, int index) {
    int stones = board[index];
    board[index] = 0;
    int ownSt = ownStoreIdx(player);
    int idx = index;
    int lastIndex = index;

    // kural 1
    if (stones == 1) {
        // tek tas: yandakine gec (yanda hep kendi hazinesi var, atlama gerekmiyor)
        idx = (idx + 1) % NUM_POS;
        board[idx]++;
        lastIndex = idx;
    } else {
        // ilk tas ayni kuyuya
        board[index]++;
        stones--;
        while (stones > 0) {
            idx = (idx + 1) % NUM_POS;
            if (isStore(idx) && idx != ownSt) continue; // rakip hazine
            board[idx]++;
            stones--;
            lastIndex = idx;
        }
    }

    bool extraTurn = (lastIndex == ownSt);

    // kural 2: ciftleme
    if (!extraTurn && !isOwnPit(player, lastIndex) && !isStore(lastIndex)) {
        if (board[lastIndex] % 2 == 0) {
            board[ownSt] += board[lastIndex];
            board[lastIndex] = 0;
        }
    }

    // kural 3: canli kuyu, 18 kuyu da bosalinca bitiyor
    bool over = (totalPitStones(board) == 0);

    int nextPlayer = player;
    if (!over) {
        int candidate = extraTurn ? player : nextInRotation(player);
        int guard = 0;
        // kuyulari bossa pas
        while (isPlayerOut(board, candidate) && guard < 3) { 
            candidate = nextInRotation(candidate); 
            guard++; 
        }
        nextPlayer = candidate;
        if (guard >= 3) over = true;
    }
    
    return {nextPlayer, over};
}

vector<int> getValidMoves(const vector<int>& board, int player) {
    vector<int> moves;
    int s = pitStart(player);
    for (int i = s; i <= s + 5; ++i) if (board[i] > 0) moves.push_back(i);
    return moves;
}

void printBoard(const vector<int>& board) {
    cout << "\n";
    cout << "  Oyuncu 3: ";
    for (int i = 15; i <= 20; ++i) cout << board[i] << " ";
    cout << " | Hazine3: " << board[0] << "\n";
    cout << "  Oyuncu 2: ";
    for (int i = 8; i <= 13; ++i) cout << board[i] << " ";
    cout << " | Hazine2: " << board[14] << "\n";
    cout << "  Oyuncu 1: ";
    for (int i = 1; i <= 6; ++i) cout << board[i] << " ";
    cout << " | Hazine1: " << board[7] << "\n\n";
}

// --- AI (max^n) ---

using ValueVec = array<double, 4>; 

ValueVec evaluateLeaf(const vector<int>& board) {
    ValueVec v{};
    for (int p = 1; p <= 3; ++p) {
        int mine = board[ownStoreIdx(p)];
        int maxOther = 0;
        for (int q = 1; q <= 3; ++q) {
            if (q != p) maxOther = max(maxOther, board[ownStoreIdx(q)]);
        }
        v[p] = mine - maxOther; 
    }
    return v;
}

ValueVec evaluateTerminal(const vector<int>& board) {
    return evaluateLeaf(board);
}

using Clock = std::chrono::steady_clock;

ValueVec maxN(vector<int> board, int player, int depth, const Clock::time_point& deadline) {
    if (totalPitStones(board) == 0) return evaluateTerminal(board);
    if (depth == 0 || Clock::now() >= deadline) return evaluateLeaf(board);

    vector<int> moves = getValidMoves(board, player);
    if (moves.empty()) return evaluateLeaf(board);

    ValueVec best{};
    double bestOwn = -1e18;
    for (int m : moves) {
        vector<int> nb = board;
        MoveResult res = applyMove(nb, player, m);
        ValueVec childVal = res.gameOver ? evaluateTerminal(nb) : maxN(nb, res.nextPlayer, depth - 1, deadline);
        
        if (childVal[player] > bestOwn) { 
            bestOwn = childVal[player]; 
            best = childVal; 
        }
        if (Clock::now() >= deadline) break; 
    }
    return best;
}

int chooseMaxNMove(const vector<int>& board, int player, int maxDepth, int timeBudgetMs = 2000) {
    vector<int> moves = getValidMoves(board, player);
    if (moves.empty()) return -1;

    static std::mt19937 rng(std::random_device{}());
    const double EPS = 1e-9;

    int bestMove = moves.front();
    Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeBudgetMs);

    // iteratif derinlestirme
    for (int d = 1; d <= maxDepth; ++d) {
        double bestOwn = -1e18;
        vector<int> bestMovesThisDepth; // esitler
        bool ranOutOfTime = false;

        for (int m : moves) {
            if (Clock::now() >= deadline) { ranOutOfTime = true; break; }
            vector<int> nb = board;
            MoveResult res = applyMove(nb, player, m);
            ValueVec childVal = res.gameOver ? evaluateTerminal(nb) : maxN(nb, res.nextPlayer, d - 1, deadline);

            if (childVal[player] > bestOwn + EPS) {
                bestOwn = childVal[player];
                bestMovesThisDepth.clear();
                bestMovesThisDepth.push_back(m);
            } else if (std::fabs(childVal[player] - bestOwn) <= EPS) {
                bestMovesThisDepth.push_back(m);
            }
        }
        if (ranOutOfTime) break;
        // esitlerden rastgele sec
        std::uniform_int_distribution<size_t> dist(0, bestMovesThisDepth.size() - 1);
        bestMove = bestMovesThisDepth[dist(rng)];
    }
    return bestMove;
}

int main() {
    cout.setf(ios::unitbuf);
    cout << "======================================\n";
    cout << "     TRIANGALA - 3 Kisilik Mangala\n";
    cout << "======================================\n";
    cout << "Aktif Kurallar:\n";
    cout << "- Orijinal Dagitim: lk tas alinan kuyuya birakilir.\n";
    cout << "- Ciftleme: Son tas rakip kuyuyu cift (2,4,6...) yaparsa kapar.\n";
    cout << "- Canli Kuyu: Kuyusu bosalan elenmez, pas gecer (tas birakilabilir).\n";
    cout << "--------------------------------------\n\n";

    bool isAI[4] = {false, false, false, false};
    int aiDepth[4] = {0, 0, 0, 0};
    
    cout << "Her koltugu kim oynasin?\n";
    for (int p = 1; p <= 3; ++p) {
        cout << "Oyuncu " << p << ": 1) Insan   2) Bilgisayar (AI)\nSeciminiz: ";
        int c; cin >> c;
        if (cin.fail()) { cin.clear(); cin.ignore(10000, '\n'); c = 1; }
        
        if (c == 2) {
            isAI[p] = true;
            cout << "  AI Zorluk: 1) Kolay(d4)  2) Orta(d6)  3) Zor(d8)\n  Seciminiz: ";
            int d; cin >> d;
            if (cin.fail() || d < 1 || d > 3) { cin.clear(); cin.ignore(10000, '\n'); d = 2; }
            aiDepth[p] = (d == 1) ? 4 : (d == 3) ? 8 : 6;
        }
    }

    vector<int> board(NUM_POS, STONES_PER_PIT);
    board[0] = board[7] = board[14] = 0;
    int player = 1;
    bool gameOver = false;
    int moveCount = 0;
    // oyun sonsuza gitmesin diye limit (simde 160'i hic gecmedi)
    const int MAX_MOVES = 1000;

    while (!gameOver) {
        cout << "--------------------------------------\n";
        cout << "Oyuncu " << player << "'in sirasi." << (isAI[player] ? " (AI)" : "") << "\n";
        printBoard(board);

        int move;
        if (isAI[player]) {
            cout << "AI dusunuyor...\n";
            move = chooseMaxNMove(board, player, aiDepth[player], 2000);
            if (move == -1) break;
            cout << "AI (Oyuncu " << player << ") " << move << " numarali kuyuyu oynadi.\n";
        } else {
            int lo = pitStart(player), hi = lo + 5;
            cout << "Oynamak istediginiz kuyuyu seciniz (" << lo << "-" << hi << "): ";
            cin >> move;

            if (cin.fail()) {
                cin.clear(); cin.ignore(10000, '\n');
                cout << "Gecersiz giris! Tekrar deneyin.\n";
                continue;
            }
            if (move < lo || move > hi || board[move] == 0) {
                cout << "Gecersiz hamle! Kendi kuyularinizdan dolu birini seciniz.\n";
                continue;
            }
        }

        MoveResult res = applyMove(board, player, move);
        player = res.nextPlayer;
        gameOver = res.gameOver;
        moveCount++;

        if (!gameOver && moveCount >= MAX_MOVES) {
            cout << "\n[Guvenlik siniri] Oyun " << MAX_MOVES
                 << " hamleyi asti; kalan taslar sahiplerine dagitilip oyun sonlandiriliyor.\n";
            for (int p = 1; p <= 3; ++p) {
                int s = pitStart(p);
                for (int i = s; i <= s + 5; ++i) { board[ownStoreIdx(p)] += board[i]; board[i] = 0; }
            }
            gameOver = true;
        }
    }

    printBoard(board);
    int scores[4] = {0, board[7], board[14], board[0]};
    int best = max({scores[1], scores[2], scores[3]});
    
    cout << "======================================\n";
    cout << "OYUN BITTI!\n";
    for (int p = 1; p <= 3; ++p) {
        cout << "Oyuncu " << p << ": " << scores[p] << " tas" << (scores[p] == best ? "  <-- KAZANAN" : "") << "\n";
    }
    cout << "======================================\n";
    return 0;
}
