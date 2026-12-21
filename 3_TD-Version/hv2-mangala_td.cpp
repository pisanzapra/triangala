// Mangala - TD ogrenme ajani (ozellik tabanli)
//   g++ -std=c++17 -O2 -o mangala_td mangala_td.cpp
//   menuden 1) egit, 2) oyna, 3) egit+oyna (agirliklar weights.txt)
// V(s) = w . phi(s),  w += alpha * (hedef - V(s)) * phi(s)
// sira rakibe gecerse sonraki V eksi isaretle giriyor (negamax)

#include <iostream>
#include <vector>
#include <array>
#include <random>
#include <climits>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>

using namespace std;

// --- kurallar ---

int ownStoreIdx(int player) { return player == 1 ? 7 : 0; }
int oppStoreIdx(int player) { return player == 1 ? 0 : 7; }
bool isOwnPit(int player, int idx) { return player == 1 ? (idx >= 1 && idx <= 6) : (idx >= 8 && idx <= 13); }
int oppositePit(int idx) { return 14 - idx; }
int otherPlayer(int player) { return player == 1 ? 2 : 1; }

bool sideEmpty(const vector<int>& b) {
    bool e1 = true, e2 = true;
    for (int i = 1; i <= 6; ++i) if (b[i] > 0) e1 = false;
    for (int i = 8; i <= 13; ++i) if (b[i] > 0) e2 = false;
    return e1 || e2;
}

void collect(vector<int>& b) {
    for (int i = 1; i <= 6; ++i) { b[7] += b[i]; b[i] = 0; }
    for (int i = 8; i <= 13; ++i) { b[0] += b[i]; b[i] = 0; }
}

struct MoveResult { int nextPlayer; bool gameOver; };

MoveResult applyMove(vector<int>& board, int player, int index) {
    int stones = board[index];
    board[index] = 0;
    int oppStore = oppStoreIdx(player);
    int ownSt = ownStoreIdx(player);
    int idx = index, lastIndex = index;
    while (stones > 0) {
        idx = (idx + 1) % 14;
        if (idx == oppStore) continue;
        board[idx]++; stones--; lastIndex = idx;
    }
    bool extraTurn = false;
    if (lastIndex == ownSt) extraTurn = true;
    else if (isOwnPit(player, lastIndex) && board[lastIndex] == 1) {
        int opp = oppositePit(lastIndex);
        if (board[opp] > 0) {
            board[ownSt] += board[opp] + board[lastIndex];
            board[opp] = 0; board[lastIndex] = 0;
        }
    }
    bool over = sideEmpty(board);
    if (over) collect(board);
    int nextPlayer = (extraTurn && !over) ? player : otherPlayer(player);
    return {nextPlayer, over};
}

vector<int> getValidMoves(const vector<int>& board, int player) {
    vector<int> moves;
    int lo = player==1?1:8, hi = player==1?6:13;
    for (int i=lo;i<=hi;++i) if (board[i]>0) moves.push_back(i);
    return moves;
}

void printBoard(const vector<int>& board) {
    cout << "\n      ";
    for (int i = 13; i >= 8; --i) cout << board[i] << "   ";
    cout << "\n " << board[0] << "                             " << board[7] << "\n      ";
    for (int i = 1; i <= 6; ++i) cout << board[i] << "   ";
    cout << "\n\n";
}

// eski minimax, test rakibi olarak
int evaluateMM(const vector<int>& board, int aiPlayer) {
    int other = otherPlayer(aiPlayer);
    return board[ownStoreIdx(aiPlayer)] - board[ownStoreIdx(other)];
}
int minimax(vector<int> board, int player, int depth, int alpha, int beta, int aiPlayer) {
    vector<int> moves = getValidMoves(board, player);
    if (depth == 0 || moves.empty() || sideEmpty(board)) return evaluateMM(board, aiPlayer);
    bool maximizing = (player == aiPlayer);
    int best = maximizing ? INT_MIN : INT_MAX;
    for (int m : moves) {
        vector<int> nb = board;
        MoveResult res = applyMove(nb, player, m);
        int val = res.gameOver ? evaluateMM(nb, aiPlayer) : minimax(nb, res.nextPlayer, depth-1, alpha, beta, aiPlayer);
        if (maximizing) { best = max(best,val); alpha = max(alpha,best); }
        else { best = min(best,val); beta = min(beta,best); }
        if (beta <= alpha) break;
    }
    return best;
}
int chooseMinimaxMove(const vector<int>& board, int aiPlayer, int depth) {
    vector<int> moves = getValidMoves(board, aiPlayer);
    int bestMove = moves.front(), bestVal = INT_MIN;
    int alpha = INT_MIN, beta = INT_MAX;
    for (int m : moves) {
        vector<int> nb = board;
        MoveResult res = applyMove(nb, aiPlayer, m);
        int val = res.gameOver ? evaluateMM(nb, aiPlayer) : minimax(nb, res.nextPlayer, depth-1, alpha, beta, aiPlayer);
        if (val > bestVal) { bestVal = val; bestMove = m; }
        alpha = max(alpha, bestVal);
    }
    return bestMove;
}

// --- deger fonksiyonu ---

const int NUM_FEATURES = 26;

array<int,12> canonicalPits(const vector<int>& board, int player) {
    array<int,12> p;
    if (player == 1) {
        for (int i = 0; i < 6; ++i) p[i] = board[1+i];
        for (int i = 0; i < 6; ++i) p[6+i] = board[8+i];
    } else {
        for (int i = 0; i < 6; ++i) p[i] = board[8+i];
        for (int i = 0; i < 6; ++i) p[6+i] = board[1+i];
    }
    return p;
}

// 0: bias
// 1-6: benim kuyular
// 7-12: rakip kuyular
// 13/14: bos kuyu sayisi (ben/rakip)
// 15/16: kapma tehdidi (ben/rakip)
// carpim ozellikleri (lineer model tek basina yakalayamiyor):
// 17: myThreat*myEmpty
// 18: oppThreat*oppEmpty
// 19: myThreat*oppThreat
// 20-25: my[i]*opp[mirror(i)]
array<double, NUM_FEATURES> extractFeatures(const array<int,12>& p) {
    array<double, NUM_FEATURES> f{};
    f[0] = 1.0;
    for (int i = 0; i < 6; ++i) f[1+i] = p[i];
    for (int i = 0; i < 6; ++i) f[7+i] = p[6+i];

    int myEmpty = 0, oppEmpty = 0;
    double myThreat = 0, oppThreat = 0;
    array<double,6> pairProduct{};
    for (int k = 0; k < 6; ++k) {
        int mirror = 5 - k;
        if (p[k] == 0) { myEmpty++; myThreat += p[6 + mirror]; }
        if (p[6+k] == 0) { oppEmpty++; oppThreat += p[mirror]; }
        pairProduct[k] = (double)p[k] * (double)p[6 + mirror];
    }
    f[13] = myEmpty; f[14] = oppEmpty; f[15] = myThreat; f[16] = oppThreat;

    f[17] = (myThreat * myEmpty) / 10.0;
    f[18] = (oppThreat * oppEmpty) / 10.0;
    f[19] = (myThreat * oppThreat) / 10.0;
    for (int k = 0; k < 6; ++k) f[20+k] = pairProduct[k] / 10.0;

    return f;
}

array<double, NUM_FEATURES> weights{};

double V(const array<double, NUM_FEATURES>& phi) {
    double s = 0;
    for (int i = 0; i < NUM_FEATURES; ++i) s += weights[i] * phi[i];
    return s;
}

// --- hibrit: minimax + yapraklarda ogrenilen V ---
// V sirasi gelenin bakisindan, rakipteyse eksi ile ekle
double evaluateHybrid(const vector<int>& board, int leafPlayer, int aiPlayer) {
    int other = otherPlayer(aiPlayer);
    double banked = board[ownStoreIdx(aiPlayer)] - board[ownStoreIdx(other)];
    double future;
    if (leafPlayer == aiPlayer) future = V(extractFeatures(canonicalPits(board, aiPlayer)));
    else future = -V(extractFeatures(canonicalPits(board, other)));
    return banked + future;
}

double minimaxHybrid(vector<int> board, int player, int depth, double alpha, double beta, int aiPlayer) {
    vector<int> moves = getValidMoves(board, player);
    if (moves.empty() || sideEmpty(board)) return evaluateMM(board, aiPlayer);
    if (depth == 0) return evaluateHybrid(board, player, aiPlayer); // yaprak -> V

    bool maximizing = (player == aiPlayer);
    double best = maximizing ? -1e18 : 1e18;
    for (int m : moves) {
        vector<int> nb = board;
        MoveResult res = applyMove(nb, player, m);
        double val = res.gameOver ? (double)evaluateMM(nb, aiPlayer)
                                   : minimaxHybrid(nb, res.nextPlayer, depth-1, alpha, beta, aiPlayer);
        if (maximizing) { best = max(best, val); alpha = max(alpha, best); }
        else { best = min(best, val); beta = min(beta, best); }
        if (beta <= alpha) break;
    }
    return best;
}

int chooseHybridMove(const vector<int>& board, int aiPlayer, int depth) {
    vector<int> moves = getValidMoves(board, aiPlayer);
    int bestMove = moves.front();
    double bestVal = -1e18;
    double alpha = -1e18, beta = 1e18;
    for (int m : moves) {
        vector<int> nb = board;
        MoveResult res = applyMove(nb, aiPlayer, m);
        double val = res.gameOver ? (double)evaluateMM(nb, aiPlayer)
                                   : minimaxHybrid(nb, res.nextPlayer, depth-1, alpha, beta, aiPlayer);
        if (val > bestVal) { bestVal = val; bestMove = m; }
        alpha = max(alpha, bestVal);
    }
    return bestMove;
}

double ALPHA = 0.001;
double GAMMA = 0.98;
mt19937 rng(chrono::steady_clock::now().time_since_epoch().count());

double targetAfter(const vector<int>& b, int player, int myBefore, int oppBefore, const MoveResult& res) {
    double reward = (b[ownStoreIdx(player)] - myBefore) - (b[ownStoreIdx(otherPlayer(player))] - oppBefore);
    if (res.gameOver) return reward;
    double vNext = V(extractFeatures(canonicalPits(b, res.nextPlayer)));
    return res.nextPlayer == player ? reward + GAMMA*vNext : reward - GAMMA*vNext;
}

struct MoveChoice { int index; array<double, NUM_FEATURES> phiState; double target; };

MoveChoice pickMove(const vector<int>& board, int player, double epsilon, bool training) {
    vector<int> moves = getValidMoves(board, player);
    array<double, NUM_FEATURES> phiState = extractFeatures(canonicalPits(board, player));

    uniform_real_distribution<double> coin(0.0, 1.0);
    if (training && coin(rng) < epsilon) {
        uniform_int_distribution<int> d(0, (int)moves.size()-1);
        int chosen = moves[d(rng)];
        vector<int> nb = board;
        int myBefore = nb[ownStoreIdx(player)], oppBefore = nb[ownStoreIdx(otherPlayer(player))];
        MoveResult res = applyMove(nb, player, chosen);
        double target = targetAfter(nb, player, myBefore, oppBefore, res);
        return {chosen, phiState, target};
    }

    int bestMove = moves[0];
    double bestVal = -1e18, bestTarget = 0;
    for (int m : moves) {
        vector<int> nb = board;
        int myBefore = nb[ownStoreIdx(player)], oppBefore = nb[ownStoreIdx(otherPlayer(player))];
        MoveResult res = applyMove(nb, player, m);
        double target = targetAfter(nb, player, myBefore, oppBefore, res);
        if (target > bestVal) { bestVal = target; bestMove = m; bestTarget = target; }
    }
    return {bestMove, phiState, bestTarget};
}

int TRAIN_SEARCH_DEPTH = 3;
int PLAY_SEARCH_DEPTH = 10; // ~170ms worst case

int playTrainingEpisode(double epsilon, int searchDepth) {
    vector<int> board(14, 4); board[0] = board[7] = 0;
    int player = 1;
    static bool flip = false;
    flip = !flip;
    if (flip) player = 2;

    while (true) {
        vector<int> moves = getValidMoves(board, player);
        if (moves.empty()) break;

        array<double, NUM_FEATURES> phiState = extractFeatures(canonicalPits(board, player));

        int index;
        uniform_real_distribution<double> coin(0.0, 1.0);
        if (coin(rng) < epsilon) {
            uniform_int_distribution<int> d(0, (int)moves.size()-1);
            index = moves[d(rng)];
        } else {
            // 1 adim yerine kucuk arama ile sec
            index = chooseHybridMove(board, player, searchDepth);
        }

        int myBefore = board[ownStoreIdx(player)], oppBefore = board[ownStoreIdx(otherPlayer(player))];
        MoveResult res = applyMove(board, player, index);
        double target = targetAfter(board, player, myBefore, oppBefore, res);

        double err = target - V(phiState);
        for (int i = 0; i < NUM_FEATURES; ++i) weights[i] += ALPHA * err * phiState[i];

        if (res.gameOver) {
            if (board[7] > board[0]) return 1;
            if (board[0] > board[7]) return 2;
            return 3;
        }
        player = res.nextPlayer;
    }
    return 3;
}

int playEvalGame(int agentPlayer, int opponentType, int opponentDepth, int randomOpeningPlies, int agentSearchDepth) {
    vector<int> board(14,4); board[0]=board[7]=0;
    int player = 1;
    for (int i = 0; i < randomOpeningPlies; ++i) {
        vector<int> moves = getValidMoves(board, player);
        if (moves.empty() || sideEmpty(board)) break;
        uniform_int_distribution<int> d(0,(int)moves.size()-1);
        MoveResult res = applyMove(board, player, moves[d(rng)]);
        player = res.nextPlayer;
    }
    while (true) {
        vector<int> moves = getValidMoves(board, player);
        if (moves.empty() || sideEmpty(board)) {
            collect(board);
            break;
        }
        int index;
        if (player == agentPlayer) {
            index = (agentSearchDepth > 0) ? chooseHybridMove(board, player, agentSearchDepth)
                                            : pickMove(board, player, 0.0, false).index;
        }
        else if (opponentType == 0) { uniform_int_distribution<int> d(0,(int)moves.size()-1); index = moves[d(rng)]; }
        else index = chooseMinimaxMove(board, player, opponentDepth);
        MoveResult res = applyMove(board, player, index);
        player = res.nextPlayer;
    }
    if (board[7] > board[0]) return 1;
    if (board[0] > board[7]) return 2;
    return 3;
}

double evalWinRateVsRandom(int numGames, int agentSearchDepth) {
    int wins = 0;
    for (int i = 0; i < numGames; ++i) { int seat=(i%2==0)?1:2; if (playEvalGame(seat,0,0,2,agentSearchDepth)==seat) wins++; }
    return (double)wins / numGames;
}
double evalWinRateVsMinimax(int numGames, int depth, int agentSearchDepth) {
    int wins = 0;
    for (int i = 0; i < numGames; ++i) { int seat=(i%2==0)?1:2; if (playEvalGame(seat,1,depth,2,agentSearchDepth)==seat) wins++; }
    return (double)wins / numGames;
}

bool loadWeights(const string& path) {
    ifstream in(path);
    if (!in) return false;
    for (int i = 0; i < NUM_FEATURES; ++i) if (!(in >> weights[i])) return false;
    return true;
}
void saveWeights(const string& path) {
    ofstream out(path);
    for (double w : weights) out << w << " ";
}

// --- modlar ---

void runTraining(long long episodes) {
    bool loaded = loadWeights("weights.txt");
    cout << (loaded ? "Onceki agirliklar (weights.txt) yuklendi, egitime devam ediliyor.\n"
                     : "Sifirdan baslaniyor (weights.txt bulunamadi).\n");
    cout << episodes << " self-play oyunuyla egitim basliyor...\n";

    auto t0 = chrono::high_resolution_clock::now();
    double epsilonStart = 0.3, epsilonEnd = 0.02;
    double alphaStart = 0.001, alphaEnd = 0.0001;
    long long checkpoint = max((long long)1000, episodes / 10);

    for (long long ep = 1; ep <= episodes; ++ep) {
        double frac = (double)ep / episodes;
        double epsilon = epsilonStart + (epsilonEnd - epsilonStart) * frac;
        ALPHA = alphaStart + (alphaEnd - alphaStart) * frac;

        // once depth 1, sonra 2, en son 3 (3 cok yavas)
        int searchDepth;
        if (frac < 0.25) searchDepth = 1;
        else if (frac < 0.70) searchDepth = 2;
        else searchDepth = 3;

        playTrainingEpisode(epsilon, searchDepth);
        if (ep % checkpoint == 0) {
            double wr1ply = evalWinRateVsRandom(100, 0);
            double wrHybrid = evalWinRateVsRandom(100, TRAIN_SEARCH_DEPTH);
            double wrMM3_1ply = evalWinRateVsMinimax(30, 3, 0);
            double wrMM3_hybrid = evalWinRateVsMinimax(30, 3, TRAIN_SEARCH_DEPTH);
            auto now = chrono::high_resolution_clock::now();
            double sec = chrono::duration<double>(now - t0).count();
            cout << "Episode " << ep << "/" << episodes << "  (derinlik=" << searchDepth
                 << ", alpha=" << ALPHA << ", sure: " << sec << "s)\n";
            cout << "  Rastgeleye karsi   -> 1-adim: " << (wr1ply*100) << "%"
                 << "   Hibrit(arama+V): " << (wrHybrid*100) << "%\n";
            cout << "  Minimax(d3)e karsi -> 1-adim: " << (wrMM3_1ply*100) << "%"
                 << "   Hibrit(arama+V): " << (wrMM3_hybrid*100) << "%\n";
            saveWeights("weights.txt");
        }
    }
    saveWeights("weights.txt");
    cout << "\nEgitim bitti. Agirliklar weights.txt dosyasina kaydedildi.\n";
}

void playVsAgent() {
    vector<int> board(14, 4); board[0] = board[7] = 0;
    int player = 1;
    int aiPlayer = 2;

    while (true) {
        if (sideEmpty(board)) {
            collect(board);
            break;
        }
        cout << "--------------------------------------\n";
        cout << "Oyuncu " << player << "'in sirasi.\n";
        printBoard(board);

        int index;
        if (player == aiPlayer) {
            cout << "Ajan dusunuyor...\n";
            index = chooseHybridMove(board, player, PLAY_SEARCH_DEPTH);
            cout << "Ajan " << index << " numarali kuyuyu oynadi.\n";
        } else {
            int lo = player==1?1:8, hi = player==1?6:13;
            cout << "Oynamak istediginiz kuyuyu seciniz (" << lo << "-" << hi << "): ";
            cin >> index;
            if (cin.fail()) { cin.clear(); cin.ignore(10000,'\n'); cout << "Gecersiz giris!\n"; continue; }
            vector<int> valid = getValidMoves(board, player);
            if (find(valid.begin(), valid.end(), index) == valid.end()) {
                cout << "Gecersiz hamle!\n"; continue;
            }
        }
        MoveResult res = applyMove(board, player, index);
        player = res.nextPlayer;
        if (res.gameOver) break;
    }

    printBoard(board);
    cout << "======================================\n";
    if (board[7] > board[0]) cout << "Sen kazandin! (" << board[7] << " - " << board[0] << ")\n";
    else if (board[0] > board[7]) cout << "Ajan kazandi. (" << board[0] << " - " << board[7] << ")\n";
    else cout << "Berabere!\n";
    cout << "======================================\n";
}

void runPlay() {
    if (!loadWeights("weights.txt")) {
        cout << "weights.txt bulunamadi! Once 1 ile egit\n";
        return;
    }
    cout << "Egitilmis ajana karsi oynuyorsun. Sen Oyuncu 1'sin.\n";
    playVsAgent();
}

// dosya yazilamiyorsa (online derleyici) bununla oyna
void runPlayInMemory() {
    cout << "\nSimdi az once egittigin ajana karsi oynayabilirsin. Sen Oyuncu 1'sin.\n";
    playVsAgent();
}

int main() {
    cout.setf(ios::unitbuf);
    cout << "======================================\n";
    cout << "   MANGALA - TD-Ogrenme Ajani\n";
    cout << "======================================\n";
    cout << "1) Egit\n";
    cout << "2) Oyna (weights.txt ile)\n";
    cout << "3) Egit ve oyna\n";
    cout << "Seciminiz: ";

    int choice;
    cin >> choice;
    if (cin.fail()) { cout << "Gecersiz secim.\n"; return 1; }

    if (choice == 2) {
        runPlay();
        return 0;
    }

    cout << "Kac bolum (episode) egitilsin?\n";
    cout << "(test icin 20000 yeter, iyi sonuc icin 300000+)\n";
    cout << "Sayi giriniz: ";
    long long episodes;
    cin >> episodes;
    if (cin.fail() || episodes <= 0) { cout << "Gecersiz sayi, varsayilan 20000 kullaniliyor.\n"; cin.clear(); cin.ignore(10000,'\n'); episodes = 20000; }

    runTraining(episodes);

    if (choice == 3) {
        runPlayInMemory();
    }
    return 0;
}
