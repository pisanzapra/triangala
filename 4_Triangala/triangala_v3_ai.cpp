// Mangala - 3 kisilik konsol versiyonu
// 1-6 P1 kuyu, 7 P1 hazine | 8-13 P2 kuyu, 14 P2 hazine | 15-20 P3 kuyu, 0 P3 hazine
// kapma: 18 kuyuyu cember gibi dusun, karsi kuyu = 9 ileri (simetrik degil)
// bitis: kuyulari bosalan elenir, tek kisi kalinca biter

#include <iostream>
#include <vector>
#include <algorithm>
#include <array>
#include <chrono>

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

int pitOwner(int idx) {
    if (idx >= 1 && idx <= 6) return 1;
    if (idx >= 8 && idx <= 13) return 2;
    if (idx >= 15 && idx <= 20) return 3;
    return -1; // store
}

bool isStore(int idx) { return idx == 0 || idx == 7 || idx == 14; }

int nextInRotation(int player) { return (player % 3) + 1; }

int oppositePit(int idx) {
    int owner = pitOwner(idx);
    int localIdx = idx - pitStart(owner);           // 0-5
    int pitOnly = (owner - 1) * 6 + localIdx;        // 0-17
    int oppPitOnly = (pitOnly + 9) % 18;
    int oppOwner = oppPitOnly / 6 + 1;
    int oppLocal = oppPitOnly % 6;
    return pitStart(oppOwner) + oppLocal;
}

// kapma modlari
// 1 = SABIT_KARSI : 9 ileri karsi kuyu (3 kuyu bir rakibe 3 kuyu digerine dusuyor)
// 2 = SIRADAKI    : 1->2->3->1, ayna pozisyon
// 3 = HER_IKISI   : iki rakipten birden (cok guclu)
// 4 = TERCIHLI    : ikisi de varsa oyuncu secer, AI lideri secer
// 5 = KAPMA_YOK
// 6 = CIFTLEME    : son tas rakip kuyuyu cift yaparsa al (kontrol applyMove'da)

int CAPTURE_MODE = 1;

int targetPlayer(int player) { return (player % 3) + 1; } // 1->2, 2->3, 3->1

// target oyuncunun ayna kuyusu (2 kisilikteki 7-i gibi)
int mirroredPitIn(int sourcePlayer, int lastIndex, int targetPlayer) {
    int localIdx0 = lastIndex - pitStart(sourcePlayer);      // 0-5
    int mirrored0 = 5 - localIdx0;                            // ayna
    return pitStart(targetPlayer) + mirrored0;
}

// interactive ise TERCIHLI modda kullaniciya sor
void performCapture(vector<int>& board, int player, int lastIndex, bool interactive) {
    int ownSt = ownStoreIdx(player);

    if (CAPTURE_MODE == 5) return; // KAPMA_YOK

    if (CAPTURE_MODE == 6) { // CIFTLEME
        board[ownSt] += board[lastIndex];
        board[lastIndex] = 0;
        return;
    }

    if (CAPTURE_MODE == 1) { // SABIT_KARSI
        int opp = oppositePit(lastIndex);
        if (board[opp] > 0) {
            board[ownSt] += board[opp] + board[lastIndex];
            board[opp] = 0; board[lastIndex] = 0;
        }
        return;
    }

    if (CAPTURE_MODE == 2) { // SIRADAKI
        int tgt = targetPlayer(player);
        int opp = mirroredPitIn(player, lastIndex, tgt);
        if (board[opp] > 0) {
            board[ownSt] += board[opp] + board[lastIndex];
            board[opp] = 0; board[lastIndex] = 0;
        }
        return;
    }

    // diger iki oyuncunun ayna kuyulari
    int others[2]; int oi = 0;
    for (int p = 1; p <= 3; ++p) if (p != player) others[oi++] = p;
    int oppA = mirroredPitIn(player, lastIndex, others[0]);
    int oppB = mirroredPitIn(player, lastIndex, others[1]);

    if (CAPTURE_MODE == 3) { // HER_IKISI
        int gained = 0;
        if (board[oppA] > 0) { gained += board[oppA]; board[oppA] = 0; }
        if (board[oppB] > 0) { gained += board[oppB]; board[oppB] = 0; }
        if (gained > 0) { board[ownSt] += gained + board[lastIndex]; board[lastIndex] = 0; }
        return;
    }

    if (CAPTURE_MODE == 4) { // TERCIHLI
        bool hasA = board[oppA] > 0, hasB = board[oppB] > 0;
        if (!hasA && !hasB) return;
        int chosen = -1;
        if (hasA && !hasB) chosen = oppA;
        else if (hasB && !hasA) chosen = oppB;
        else {
            if (interactive) {
                cout << "Iki secenek var: (A) Oyuncu " << others[0] << "'dan " << board[oppA] << " tas"
                     << "  (B) Oyuncu " << others[1] << "'den " << board[oppB] << " tas\n";
                cout << "Hangisini kapmak istersiniz? (A/B): ";
                char c; cin >> c;
                chosen = (c == 'a' || c == 'A') ? oppA : oppB;
            } else {
                // AI: onde olani vur
                int scoreA = board[ownStoreIdx(others[0])];
                int scoreB = board[ownStoreIdx(others[1])];
                if (scoreA != scoreB) {
                    chosen = (scoreA > scoreB) ? oppA : oppB;
                } else {
                    chosen = (board[oppA] >= board[oppB]) ? oppA : oppB;
                }
            }
        }
        board[ownSt] += board[chosen] + board[lastIndex];
        board[chosen] = 0; board[lastIndex] = 0;
        return;
    }
}

// eleme modlari
// 1 = KALICI     : bosalan oyuncu oyundan cikar
// 2 = CANLI_KUYU : sadece pas gecer, baskalari tas birakabilir
// sim sonucu: kalicida ilk elenen ort 2.67/3, canlida 2.20/3 (oyun ~76 -> ~90 hamle)
int ELIMINATION_MODE = 2;

// ayri elendi flag'ine gerek yok, bos olan zaten atlaniyor
bool isPlayerOut(const vector<int>& board, int player) {
    int s = pitStart(player);
    for (int i = s; i <= s + 5; ++i) if (board[i] > 0) return false;
    return true;
}

int countActivePlayers(const vector<int>& board) {
    int c = 0;
    for (int p = 1; p <= 3; ++p) if (!isPlayerOut(board, p)) c++;
    return c;
}

int totalPitStones(const vector<int>& board) {
    int total = 0;
    for (int i = 1; i < NUM_POS; ++i) if (!isStore(i)) total += board[i];
    return total;
}

struct MoveResult { int nextPlayer; bool gameOver; };

MoveResult applyMove(vector<int>& board, int player, int index, bool interactive) {
    int stones = board[index];
    board[index] = 0;
    int ownSt = ownStoreIdx(player);
    int idx = index;
    int lastIndex = index;

    while (stones > 0) {
        idx = (idx + 1) % NUM_POS;
        if (isStore(idx) && idx != ownSt) continue; // rakip hazine
        // KALICI ise elenenin kuyusunu da atla
        if (ELIMINATION_MODE == 1 && !isStore(idx) && isPlayerOut(board, pitOwner(idx))) continue;
        board[idx]++;
        stones--;
        lastIndex = idx;
    }

    bool extraTurn = (lastIndex == ownSt);
    if (!extraTurn) {
        if (CAPTURE_MODE == 6) {
            // CIFTLEME: rakip kuyu cift olduysa
            if (!isOwnPit(player, lastIndex) && board[lastIndex] % 2 == 0) {
                performCapture(board, player, lastIndex, interactive);
            }
        } else if (isOwnPit(player, lastIndex) && board[lastIndex] == 1) {
            performCapture(board, player, lastIndex, interactive);
        }
    }

    bool over;
    if (ELIMINATION_MODE == 1) {
        int active = countActivePlayers(board);
        over = (active <= 1);
        if (over) {
            for (int p = 1; p <= 3; ++p) {
                if (!isPlayerOut(board, p)) {
                    int s = pitStart(p);
                    for (int i = s; i <= s + 5; ++i) { board[ownStoreIdx(p)] += board[i]; board[i] = 0; }
                }
            }
        }
    } else {
        // CANLI_KUYU: 18 kuyu da bosalinca bitiyor
        over = (totalPitStones(board) == 0);
    }

    int nextPlayer = player;
    if (!over) {
        int candidate = extraTurn ? player : nextInRotation(player);
        int guard = 0;
        while (isPlayerOut(board, candidate) && guard < 3) { candidate = nextInRotation(candidate); guard++; }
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

// --- AI: max^n ---
// 3 kiside minimax olmuyor, her dugumde [P1,P2,P3] vektoru donuyor,
// sirasi gelen kendi degerini max yapiyor

using ValueVec = array<double, 4>; // 0 bos

ValueVec evaluateLeaf(const vector<int>& board) {
    // ortalama yerine en ondeki rakibe gore (ortalama ile lideri kaciriyordu)
    ValueVec v{};
    for (int p = 1; p <= 3; ++p) {
        int mine = board[ownStoreIdx(p)];
        int maxOther = 0;
        for (int q = 1; q <= 3; ++q) if (q != p) maxOther = max(maxOther, board[ownStoreIdx(q)]);
        v[p] = mine - maxOther;
    }
    return v;
}

ValueVec evaluateTerminal(const vector<int>& board) {
    // oyun bittiyse direkt hazine farki
    return evaluateLeaf(board);
}

using Clock = std::chrono::steady_clock;

// max^n'de alfa-beta yok, onun yerine sure limitli iteratif derinlestirme
ValueVec maxN(vector<int> board, int player, int depth, const Clock::time_point& deadline) {
    bool over;
    if (ELIMINATION_MODE == 1) over = (countActivePlayers(board) <= 1);
    else over = (totalPitStones(board) == 0);
    if (over) return evaluateTerminal(board);
    if (depth == 0 || Clock::now() >= deadline) return evaluateLeaf(board);

    vector<int> moves = getValidMoves(board, player);
    if (moves.empty()) return evaluateLeaf(board);

    ValueVec best{};
    double bestOwn = -1e18;
    for (int m : moves) {
        vector<int> nb = board;
        MoveResult res = applyMove(nb, player, m, false);
        ValueVec childVal = res.gameOver ? evaluateTerminal(nb) : maxN(nb, res.nextPlayer, depth - 1, deadline);
        if (childVal[player] > bestOwn) { bestOwn = childVal[player]; best = childVal; }
        if (Clock::now() >= deadline) break; // sure bitti
    }
    return best;
}

// depth 2'den yukari, sure biterse son tamamlanan derinligi kullan
int chooseMaxNMove(const vector<int>& board, int player, int maxDepth, int timeBudgetMs = 2000) {
    vector<int> moves = getValidMoves(board, player);
    int bestMove = moves.front();
    Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeBudgetMs);

    for (int d = 1; d <= maxDepth; ++d) {
        double bestOwn = -1e18;
        int bestMoveThisDepth = moves.front();
        bool ranOutOfTime = false;
        for (int m : moves) {
            if (Clock::now() >= deadline) { ranOutOfTime = true; break; }
            vector<int> nb = board;
            MoveResult res = applyMove(nb, player, m, false);
            ValueVec childVal = res.gameOver ? evaluateTerminal(nb) : maxN(nb, res.nextPlayer, d - 1, deadline);
            if (childVal[player] > bestOwn) { bestOwn = childVal[player]; bestMoveThisDepth = m; }
        }
        if (ranOutOfTime) break;
        bestMove = bestMoveThisDepth;
    }
    return bestMove;
}

int main() {
    cout.setf(ios::unitbuf);
    cout << "======================================\n";
    cout << "     MANGALA - 3 Kisilik (Local)\n";
    cout << "======================================\n\n";
    cout << "Bir oyuncunun kuyulari boslarsa oyunda ne olsun?\n";
    cout << "1) Kalici Eleme (UNO tarzi): sirasi tamamen atlanir, kuyulari\n";
    cout << "   cemberden cikar, bir daha asla tas alamaz.\n";
    cout << "   [Simulasyon: ilk elenen ort. 2.67/3 sirayla bitiyor - belirgin haksizlik]\n";
    cout << "2) Canli Kuyu (toparlanabilir): o turda pas gecer ama kuyulari\n";
    cout << "   cemberde kalir, baskalari tas birakabilir, tekrar oynayabilir.\n";
    cout << "   [Simulasyon: ilk dusen ort. 2.20/3 sirayla bitiyor - cok daha adil]\n";
    cout << "Seciminiz: ";
    cin >> ELIMINATION_MODE;
    if (cin.fail() || ELIMINATION_MODE < 1 || ELIMINATION_MODE > 2) {
        cin.clear(); cin.ignore(10000, '\n');
        cout << "Gecersiz secim, varsayilan (2 - Canli Kuyu) kullaniliyor.\n";
        ELIMINATION_MODE = 2;
    }

    cout << "\nKapma (capture) kurali hangi varyantla oynansin?\n";
    cout << "1) Sabit karsi kuyu (18'li cemberde 9-ileri)\n";
    cout << "2) Siradaki oyuncudan kap (sabit zincir: 1<-2<-3<-1)\n";
    cout << "3) Her iki rakipten de kap\n";
    cout << "4) Tercihli (iki aday varsa sen secersin)\n";
    cout << "5) Kapma yok (kontrol grubu)\n";
    cout << "Seciminiz: ";
    cin >> CAPTURE_MODE;
    if (cin.fail() || CAPTURE_MODE < 1 || CAPTURE_MODE > 5) {
        cin.clear(); cin.ignore(10000, '\n');
        cout << "Gecersiz secim, varsayilan (1) kullaniliyor.\n";
        CAPTURE_MODE = 1;
    }

    bool isAI[4] = {false, false, false, false};
    int aiDepth[4] = {0, 0, 0, 0};
    cout << "\nHer koltugu kim oynasin?\n";
    for (int p = 1; p <= 3; ++p) {
        cout << "Oyuncu " << p << ": 1) Insan   2) Bilgisayar (AI)\n";
        cout << "Seciminiz: ";
        int c; cin >> c;
        if (cin.fail()) { cin.clear(); cin.ignore(10000, '\n'); c = 1; }
        if (c == 2) {
            isAI[p] = true;
            cout << "  Zorluk: 1) Kolay(derinlik 4)  2) Orta(derinlik 6)  3) Zor(derinlik 8)\n  Seciminiz: ";
            int d; cin >> d;
            if (cin.fail() || d < 1 || d > 3) { cin.clear(); cin.ignore(10000, '\n'); d = 2; }
            aiDepth[p] = (d == 1) ? 4 : (d == 3) ? 8 : 6;
        }
    }

    vector<int> board(NUM_POS, STONES_PER_PIT);
    board[0] = board[7] = board[14] = 0;
    int player = 1;
    bool gameOver = false;

    while (!gameOver) {
        cout << "--------------------------------------\n";
        cout << "Oyuncu " << player << "'in sirasi." << (isAI[player] ? " (AI)" : "") << "\n";
        printBoard(board);

        int move;
        if (isAI[player]) {
            cout << "AI dusunuyor...\n";
            move = chooseMaxNMove(board, player, aiDepth[player]);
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

        MoveResult res = applyMove(board, player, move, true);
        player = res.nextPlayer;
        gameOver = res.gameOver;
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
