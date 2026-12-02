// Cribles de nombres premiers (Eratosthene, Wheel mod 30, Sundaram, segmente)
// Compilable en WebAssembly (emscripten) ou en natif pour tester (-DNATIVE_TEST).
// Toutes les fonctions prennent/retournent des double (pas de BigInt cote JS).
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define EXPORT extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT extern "C"
#endif

typedef uint8_t u8;
typedef uint64_t u64;

static u64 isqrt(u64 n) {
    u64 r = (u64)std::sqrt((double)n);
    while (r * r > n) r--;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}

// ---------- 1) Eratosthene, impairs seulement (index i <-> 2i+3) ----------
EXPORT double sieve_eratosthene(double dmax) {
    u64 n = (u64)dmax;
    if (n < 2) return 0;
    u64 size = (n - 1) / 2;                 // impairs 3..n
    u8* c = (u8*)malloc(size ? size : 1);
    if (!c) return -1;
    memset(c, 1, size);
    for (u64 p = 3; p * p <= n; p += 2)
        if (c[(p - 3) / 2])
            for (u64 j = (p * p - 3) / 2; j < size; j += p) c[j] = 0;
    u64 count = 1;                          // le nombre 2
    for (u64 i = 0; i < size; i++) count += c[i];
    free(c);
    return (double)count;
}

// ---------- 2) Vraie roue mod 30 : on ne stocke que les 8 residus premiers avec 30 ----------
static const int RES[8] = {1, 7, 11, 13, 17, 19, 23, 29};
static const int GAP[8] = {6, 4, 2, 4, 2, 4, 6, 2};   // ecart jusqu'au residu suivant
static int POS[30];

static inline u64 wIndex(u64 v) { return (v / 30) * 8 + POS[v % 30]; }
static inline u64 wValue(u64 i) { return (i >> 3) * 30 + RES[i & 7]; }

EXPORT double sieve_wheel30(double dmax) {
    u64 n = (u64)dmax;
    if (n < 2) return 0;
    for (int i = 0; i < 30; i++) POS[i] = -1;
    for (int i = 0; i < 8; i++) POS[RES[i]] = i;

    u64 size = (n / 30 + 1) * 8;
    u8* c = (u8*)malloc(size);
    if (!c) return -1;
    memset(c, 1, size);
    c[0] = 0;                               // 1 n'est pas premier
    for (u64 i = 1; i < size; i++) {
        u64 m = wValue(i);
        if (m * m > n) break;
        if (!c[i]) continue;
        // multiples m*k, k >= m et k premier avec 30
        u64 k = m; int r = (int)(i & 7);
        while (m * k <= n) {
            c[wIndex(m * k)] = 0;
            k += GAP[r]; r = (r + 1) & 7;
        }
    }
    u64 count = (n >= 2) + (n >= 3) + (n >= 5);
    for (u64 i = 1; i < size; i++)
        if (c[i] && wValue(i) <= n) count++;
    free(c);
    return (double)count;
}

// ---------- 3) Sundaram : k = i + j + 2ij est elimine, premiers = 2k+1 ----------
EXPORT double sieve_sundaram(double dmax) {
    u64 n = (u64)dmax;
    if (n < 2) return 0;
    u64 N = (n - 1) / 2;
    u8* c = (u8*)malloc(N + 1);
    if (!c) return -1;
    memset(c, 1, N + 1);
    for (u64 i = 1; 3 * i + 1 <= N; i++) {
        u64 step = 2 * i + 1;               // k(j+1) - k(j) = 2i+1
        for (u64 k = 3 * i + 1; k <= N; k += step) c[k] = 0;
    }
    u64 count = 1;                          // le nombre 2
    for (u64 k = 1; k <= N; k++) count += c[k];
    free(c);
    return (double)count;
}

// ---------- 4) Crible segmente : compte les premiers dans [lo, hi) ----------
// Chaque worker JS appelle cette fonction sur sa tranche (pas besoin de SharedArrayBuffer).
EXPORT double count_range(double dlo, double dhi) {
    u64 lo = (u64)dlo, hi = (u64)dhi;
    if (hi <= lo) return 0;
    u64 count = 0;
    if (lo <= 2 && 2 < hi) count++;
    u64 a = lo < 3 ? 3 : lo;
    if (a % 2 == 0) a++;
    if (a >= hi) return (double)count;

    // petits premiers impairs <= sqrt(hi-1)
    u64 r = isqrt(hi - 1);
    std::vector<u8> sm(r / 2 + 2, 1);
    std::vector<u64> primes;
    for (u64 p = 3; p <= r; p += 2) {
        if (!sm[p / 2]) continue;
        primes.push_back(p);
        for (u64 j = p * p; j <= r; j += 2 * p) sm[j / 2] = 0;
    }

    const u64 B = 1 << 16;                  // 64 Ko : tient dans le cache L2
    std::vector<u8> buf(B);
    for (u64 base = a; base < hi; base += 2 * B) {
        u64 cnt = (hi - base + 1) / 2;
        if (cnt > B) cnt = B;
        u64 last = base + 2 * (cnt - 1);
        memset(buf.data(), 1, cnt);
        for (u64 p : primes) {
            if (p * p > last) break;
            u64 first = p * p;
            if (first < base) {
                first = ((base + p - 1) / p) * p;
                if (first % 2 == 0) first += p;
            }
            for (u64 j = (first - base) / 2; j < cnt; j += p) buf[j] = 0;
        }
        for (u64 j = 0; j < cnt; j++) count += buf[j];
    }
    return (double)count;
}

// ---------- test natif : g++ -O3 -DNATIVE_TEST src/sieve.cpp -o test && ./test ----------
#ifdef NATIVE_TEST
#include <cstdio>
int main() {
    struct { u64 n, pi; } T[] = {{0,0},{1,0},{2,1},{3,2},{4,2},{5,3},{10,4},{29,10},{30,10},{31,11},
        {100,25},{1000,168},{10000,1229},{1000000,78498},{10000000,664579},{100000000,5761455}};
    int bad = 0;
    for (auto& t : T) {
        double r[5] = {sieve_eratosthene((double)t.n), sieve_wheel30((double)t.n), sieve_sundaram((double)t.n),
                       count_range(0, (double)t.n + 1),
                       count_range(0, (double)(t.n / 2 + 1)) + count_range((double)(t.n / 2 + 1), (double)t.n + 1)};
        for (double x : r) if ((u64)x != t.pi) { printf("ERREUR n=%llu attendu=%llu obtenu=%.0f\n",
            (unsigned long long)t.n, (unsigned long long)t.pi, x); bad++; }
    }
    printf(bad ? "ECHEC\n" : "OK : tous les cribles donnent les bons resultats\n");
    return bad;
}
#endif
