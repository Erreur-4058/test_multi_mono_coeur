// Cribles de nombres premiers (Eratosthene, Wheel mod 30, Sundaram, segmente)
// Compilable en WebAssembly (emscripten) ou en natif pour tester (-DNATIVE_TEST).
// Toutes les fonctions prennent/retournent des double (pas de BigInt cote JS).
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>
#include <numeric>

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

// ---------- 5) Somme des 1/ln(ln(ln(x))) (version WASM de Somme_vEtudiant.cpp) ----------
// Les valeurs x_i dans [10, 99999] sont generees a la volee par un hash de l'indice i
// (splitmix64) : resultat deterministe, independant du nombre de threads, sans tableau en RAM
// (donc calcul "pur", non limite par la bande passante memoire).
static inline double unitHash(u64 i) {
    u64 z = i + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z ^= z >> 31;
    return (double)(z >> 11) * (1.0 / 9007199254740992.0);   // [0,1)
}
EXPORT double somme_range(double dlo, double dhi) {
    u64 lo = (u64)dlo, hi = (u64)dhi;
    double r = 0.0;
    for (u64 i = lo; i < hi; i++) {
        double v = 10.0 + unitHash(i) * 99989.0;
        for (int it = 0; it < 3; it++) v = std::log(std::fabs(v) + 1.0);
        r += 1.0 / v;
    }
    return r;
}

// ---------- 6) Tri : QuickSort corrige + std::sort (version WASM de TriTableau.hpp) ----------
// Corrections par rapport a l'original : pivot median-de-3 + partition de Hoare (pas de O(n^2) sur
// donnees triees ou egales), on traite la petite partie d'abord (pile bornee a ~64 niveaux),
// insertion pour les petits blocs, et plus de pile "size_t(-1)".
static void insertionSort(double* a, long lo, long hi) {
    for (long i = lo + 1; i <= hi; i++) {
        double x = a[i]; long j = i - 1;
        while (j >= lo && a[j] > x) { a[j + 1] = a[j]; j--; }
        a[j + 1] = x;
    }
}
static void quickSort(double* a, long n) {
    if (n < 2) return;
    long stk[128]; int top = 0;
    stk[top++] = 0; stk[top++] = n - 1;
    while (top) {
        long hi = stk[--top], lo = stk[--top];
        while (hi - lo > 16) {
            long mid = lo + (hi - lo) / 2;
            if (a[mid] < a[lo]) std::swap(a[mid], a[lo]);
            if (a[hi] < a[lo]) std::swap(a[hi], a[lo]);
            if (a[hi] < a[mid]) std::swap(a[hi], a[mid]);
            double p = a[mid]; long i = lo, j = hi;
            while (i <= j) {
                while (a[i] < p) i++;
                while (a[j] > p) j--;
                if (i <= j) { std::swap(a[i], a[j]); i++; j--; }
            }
            if (j - lo < hi - i) { if (i < hi) { stk[top++] = i; stk[top++] = hi; } hi = j; }
            else                 { if (lo < j) { stk[top++] = lo; stk[top++] = j; } lo = i; }
        }
        insertionSort(a, lo, hi);
    }
}
static double* g_sort = nullptr; static u64 g_sortN = 0;
EXPORT double sort_prepare(double dlo, double dhi) {      // genere les valeurs [0,99999) des indices lo..hi-1
    u64 lo = (u64)dlo, hi = (u64)dhi;
    free(g_sort); g_sort = nullptr; g_sortN = 0;
    u64 n = hi > lo ? hi - lo : 0;
    g_sort = (double*)malloc(n ? n * 8 : 8);
    if (!g_sort) return -1;
    for (u64 i = 0; i < n; i++) g_sort[i] = unitHash(lo + i) * 99999.0;
    g_sortN = n;
    return (double)n;
}
EXPORT double sort_exec(double mode) {                    // 0 = QuickSort corrige, 1 = std::sort
    if (mode == 0) quickSort(g_sort, (long)g_sortN); else std::sort(g_sort, g_sort + g_sortN);
    return 0;
}
EXPORT double sort_check() {
    for (u64 i = 1; i < g_sortN; i++) if (g_sort[i - 1] > g_sort[i]) return 0;
    return 1;
}
EXPORT double sort_ptr() { return (double)(uintptr_t)g_sort; }
EXPORT double sort_free() { free(g_sort); g_sort = nullptr; g_sortN = 0; return 0; }

// ---------- 7) Hierarchie memoire : latence (pointer chasing) et bande passante (lecture sequentielle) ----------
static u64* g_mem = nullptr; static u64 g_memN = 0;
EXPORT double mem_prepare(double dbytes) {
    free(g_mem); g_mem = nullptr;
    u64 lines = (u64)dbytes / 64; if (lines < 2) lines = 2;
    g_memN = lines * 8;
    g_mem = (u64*)malloc(g_memN * 8);
    if (!g_mem) return -1;
    std::vector<uint32_t> p(lines);
    std::iota(p.begin(), p.end(), 0u);
    u64 x = 88172645463325252ULL;
    for (u64 i = lines - 1; i > 0; i--) {                  // Sattolo : un seul grand cycle aleatoire
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        std::swap(p[i], p[x % i]);
    }
    for (u64 k = 0; k < lines; k++) {
        u64 cur = (u64)p[k] * 8, nxt = (u64)p[(k + 1) % lines] * 8;
        g_mem[cur] = nxt;
        for (int t = 1; t < 8; t++) g_mem[cur + t] = k;
    }
    return (double)lines;
}
EXPORT double mem_chase(double dsteps) {                  // chaque acces depend du precedent
    u64 steps = (u64)dsteps, idx = 0;
    for (u64 s = 0; s < steps; s++) idx = g_mem[idx];
    return (double)idx;
}
EXPORT double mem_scan(double dreps) {                    // lecture sequentielle de tout le tampon
    u64 reps = (u64)dreps, a0 = 0, a1 = 0, a2 = 0, a3 = 0;
    for (u64 r = 0; r < reps; r++)
        for (u64 i = 0; i + 4 <= g_memN; i += 4) { a0 += g_mem[i]; a1 += g_mem[i + 1]; a2 += g_mem[i + 2]; a3 += g_mem[i + 3]; }
    return (double)(a0 + a1 + a2 + a3);
}
EXPORT double mem_free() { free(g_mem); g_mem = nullptr; g_memN = 0; return 0; }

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
    { double a = somme_range(0, 100000), b = somme_range(0, 40000) + somme_range(40000, 100000);
      if (std::fabs(a - b) > 1e-9 * a || !(a > 0)) { printf("ERREUR somme_range\n"); bad++; } }
    { // tri : cas pieges (egaux, tries, inverses, aleatoires, tailles limites)
      for (long n : {0L, 1L, 2L, 3L, 17L, 100L, 100000L}) for (int pat = 0; pat < 4; pat++) {
        std::vector<double> v(n);
        for (long i = 0; i < n; i++) v[i] = pat == 0 ? 5.0 : pat == 1 ? (double)i : pat == 2 ? (double)(n - i) : unitHash(i) * 1000;
        std::vector<double> ref = v; std::sort(ref.begin(), ref.end());
        quickSort(v.data(), n);
        if (v != ref) { printf("ERREUR quickSort n=%ld pat=%d\n", n, pat); bad++; }
      }
      sort_prepare(0, 200000);  sort_exec(0); if (sort_check() != 1) { printf("ERREUR sort mode0\n"); bad++; }
      sort_prepare(0, 200000);  sort_exec(1); if (sort_check() != 1) { printf("ERREUR sort mode1\n"); bad++; }
      sort_free();
      if (mem_prepare(1 << 20) < 0) { printf("ERREUR mem\n"); bad++; } else { mem_chase(100000); mem_scan(2); mem_free(); }
    }
    printf(bad ? "ECHEC\n" : "OK : tous les cribles donnent les bons resultats\n");
    return bad;
}
#endif
