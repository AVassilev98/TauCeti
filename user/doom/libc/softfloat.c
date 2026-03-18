// Soft-float and compiler builtins for RV32 without libgcc
// Provides IEEE 754 single and double precision arithmetic

typedef union { float f; unsigned int u; } fu;
typedef union { double d; unsigned long long u; } du;

#define F_SIGN(x)  ((x) >> 31)
#define F_EXP(x)   (((x) >> 23) & 0xFF)
#define F_MANT(x)  ((x) & 0x7FFFFF)

#define D_SIGN(x)  ((unsigned int)((x) >> 63))
#define D_EXP(x)   ((int)(((x) >> 52) & 0x7FF))
#define D_MANT(x)  ((x) & 0xFFFFFFFFFFFFFULL)

// ---- 64-bit shift helpers (RV32 lacks 64-bit shift instructions) ----
// These must use only 32-bit operations to avoid recursion.
// The compiler represents unsigned long long as a pair of 32-bit registers.

typedef union { unsigned long long ull; struct { unsigned int lo, hi; } w; } u64_parts;
typedef union { long long ll; struct { unsigned int lo; int hi; } w; } s64_parts;

unsigned long long __lshrdi3(unsigned long long a, int b)
{
    u64_parts in, out;
    in.ull = a;
    if (b == 0) return a;
    if (b >= 32) {
        out.w.lo = in.w.hi >> (b - 32);
        out.w.hi = 0;
    } else {
        out.w.lo = (in.w.lo >> b) | (in.w.hi << (32 - b));
        out.w.hi = in.w.hi >> b;
    }
    return out.ull;
}

unsigned long long __ashldi3(unsigned long long a, int b)
{
    u64_parts in, out;
    in.ull = a;
    if (b == 0) return a;
    if (b >= 32) {
        out.w.hi = in.w.lo << (b - 32);
        out.w.lo = 0;
    } else {
        out.w.hi = (in.w.hi << b) | (in.w.lo >> (32 - b));
        out.w.lo = in.w.lo << b;
    }
    return out.ull;
}

long long __ashrdi3(long long a, int b)
{
    s64_parts in;
    u64_parts out;
    in.ll = a;
    if (b == 0) return a;
    if (b >= 32) {
        out.w.lo = (unsigned int)(in.w.hi >> (b - 32));
        out.w.hi = (unsigned int)(in.w.hi >> 31); // sign extend
    } else {
        out.w.lo = (in.w.lo >> b) | ((unsigned int)in.w.hi << (32 - b));
        out.w.hi = (unsigned int)(in.w.hi >> b);
    }
    return (long long)out.ull;
}

// ---- Integer helpers ----

int abs(int x) { return x < 0 ? -x : x; }
double fabs(double x) { du d = {x}; d.u &= 0x7FFFFFFFFFFFFFFFULL; return d.d; }

// 64-bit unsigned division
unsigned long long __udivdi3(unsigned long long a, unsigned long long b)
{
    if (b == 0) return 0;
    unsigned long long quot = 0, bit = 1;
    while (b <= a && !(b & ((unsigned long long)1 << 63))) { b <<= 1; bit <<= 1; }
    while (bit) {
        if (a >= b) { a -= b; quot |= bit; }
        b >>= 1; bit >>= 1;
    }
    return quot;
}

// 64-bit signed division
long long __divdi3(long long a, long long b)
{
    int neg = 0;
    unsigned long long ua, ub;
    if (a < 0) { neg = !neg; ua = (unsigned long long)(-a); } else ua = (unsigned long long)a;
    if (b < 0) { neg = !neg; ub = (unsigned long long)(-b); } else ub = (unsigned long long)b;
    unsigned long long q = __udivdi3(ua, ub);
    return neg ? -(long long)q : (long long)q;
}

// 64-bit modulo
long long __moddi3(long long a, long long b)
{
    return a - __divdi3(a, b) * b;
}

unsigned long long __umoddi3(unsigned long long a, unsigned long long b)
{
    return a - __udivdi3(a, b) * b;
}

// ---- Single-precision float (32-bit) ----

float __addsf3(float a, float b)
{
    fu fa = {a}, fb = {b}, fr;

    int sa = F_SIGN(fa.u), sb = F_SIGN(fb.u);
    int ea = F_EXP(fa.u), eb = F_EXP(fb.u);
    unsigned int ma = F_MANT(fa.u), mb = F_MANT(fb.u);

    // Handle zeros
    if (ea == 0 && ma == 0) return b;
    if (eb == 0 && mb == 0) return a;

    // Add implicit bit
    ma |= 0x800000;
    mb |= 0x800000;

    // Align exponents
    int diff = ea - eb;
    if (diff > 0) { mb >>= diff; eb = ea; }
    else if (diff < 0) { ma >>= -diff; ea = eb; }

    int er = ea;
    unsigned int mr;

    if (sa == sb) {
        // Same sign: add mantissas
        mr = ma + mb;
        if (mr & 0x1000000) { mr >>= 1; er++; }
    } else {
        // Different signs: subtract
        if (ma >= mb) {
            mr = ma - mb;
        } else {
            mr = mb - ma;
            sa = sb;
        }
        if (mr == 0) { fr.u = 0; return fr.f; }
        while (!(mr & 0x800000) && er > 0) { mr <<= 1; er--; }
    }

    if (er <= 0) { fr.u = (unsigned int)sa << 31; return fr.f; }
    if (er >= 0xFF) { fr.u = ((unsigned int)sa << 31) | 0x7F800000; return fr.f; }

    fr.u = ((unsigned int)sa << 31) | ((unsigned int)er << 23) | (mr & 0x7FFFFF);
    return fr.f;
}

float __subsf3(float a, float b)
{
    fu fb = {b};
    fb.u ^= 0x80000000;
    return __addsf3(a, fb.f);
}

float __mulsf3(float a, float b)
{
    fu fa = {a}, fb = {b}, fr;
    int sign = F_SIGN(fa.u) ^ F_SIGN(fb.u);
    int ea = F_EXP(fa.u), eb = F_EXP(fb.u);
    unsigned int ma = F_MANT(fa.u) | 0x800000;
    unsigned int mb = F_MANT(fb.u) | 0x800000;

    if (ea == 0 || eb == 0) { fr.u = (unsigned int)sign << 31; return fr.f; }
    if (ea == 0xFF || eb == 0xFF) { fr.u = ((unsigned int)sign << 31) | 0x7F800000; return fr.f; }

    int er = ea + eb - 127;
    unsigned long long prod = (unsigned long long)ma * mb;
    if (prod & ((unsigned long long)1 << 47)) { prod >>= 24; er++; }
    else prod >>= 23;

    if (er <= 0) { fr.u = (unsigned int)sign << 31; return fr.f; }
    if (er >= 0xFF) { fr.u = ((unsigned int)sign << 31) | 0x7F800000; return fr.f; }

    fr.u = ((unsigned int)sign << 31) | ((unsigned int)er << 23) | ((unsigned int)prod & 0x7FFFFF);
    return fr.f;
}

float __divsf3(float a, float b)
{
    fu fa = {a}, fb = {b}, fr;
    int sign = F_SIGN(fa.u) ^ F_SIGN(fb.u);
    int ea = F_EXP(fa.u), eb = F_EXP(fb.u);
    unsigned int ma = F_MANT(fa.u) | 0x800000;
    unsigned int mb = F_MANT(fb.u) | 0x800000;

    if (ea == 0) { fr.u = (unsigned int)sign << 31; return fr.f; }
    if (eb == 0) { fr.u = ((unsigned int)sign << 31) | 0x7F800000; return fr.f; }

    int er = ea - eb + 127;
    unsigned long long dividend = (unsigned long long)ma << 23;
    unsigned int quot = (unsigned int)__udivdi3(dividend, mb);
    if (quot & 0x1000000) { quot >>= 1; er++; }

    if (er <= 0) { fr.u = (unsigned int)sign << 31; return fr.f; }
    if (er >= 0xFF) { fr.u = ((unsigned int)sign << 31) | 0x7F800000; return fr.f; }

    fr.u = ((unsigned int)sign << 31) | ((unsigned int)er << 23) | (quot & 0x7FFFFF);
    return fr.f;
}

int __fixsfsi(float a)
{
    fu fa = {a};
    int sign = F_SIGN(fa.u);
    int exp = F_EXP(fa.u) - 127;
    unsigned int mant = F_MANT(fa.u) | 0x800000;
    if (exp < 0) return 0;
    if (exp >= 31) return sign ? (-2147483647 - 1) : 2147483647;
    int result = (exp >= 23) ? (int)(mant << (exp - 23)) : (int)(mant >> (23 - exp));
    return sign ? -result : result;
}

float __floatsisf(int a)
{
    fu fr;
    if (a == 0) { fr.u = 0; return fr.f; }
    unsigned int sign = 0, val;
    if (a < 0) { sign = 1; val = (unsigned int)(-(long long)a); } else val = (unsigned int)a;
    int exp = 150;
    while (val & 0xFF000000) { val >>= 1; exp++; }
    while (!(val & 0x800000)) { val <<= 1; exp--; }
    fr.u = (sign << 31) | ((unsigned int)exp << 23) | (val & 0x7FFFFF);
    return fr.f;
}

// ---- Double-precision float (64-bit) ----

double __adddf3(double a, double b)
{
    du da = {a}, db = {b}, dr;
    int sa = D_SIGN(da.u), sb = D_SIGN(db.u);
    int ea = D_EXP(da.u), eb = D_EXP(db.u);
    unsigned long long ma = D_MANT(da.u), mb = D_MANT(db.u);

    if (ea == 0 && ma == 0) return b;
    if (eb == 0 && mb == 0) return a;

    ma |= 0x10000000000000ULL;
    mb |= 0x10000000000000ULL;

    int diff = ea - eb;
    if (diff > 0) { mb >>= diff; eb = ea; }
    else if (diff < 0) { ma >>= -diff; ea = eb; }

    int er = ea;
    unsigned long long mr;

    if (sa == sb) {
        mr = ma + mb;
        if (mr & 0x20000000000000ULL) { mr >>= 1; er++; }
    } else {
        if (ma >= mb) { mr = ma - mb; }
        else { mr = mb - ma; sa = sb; }
        if (mr == 0) { dr.u = 0; return dr.d; }
        while (!(mr & 0x10000000000000ULL) && er > 0) { mr <<= 1; er--; }
    }

    if (er <= 0) { dr.u = (unsigned long long)sa << 63; return dr.d; }
    if (er >= 0x7FF) { dr.u = ((unsigned long long)sa << 63) | 0x7FF0000000000000ULL; return dr.d; }

    dr.u = ((unsigned long long)sa << 63) | ((unsigned long long)er << 52) | (mr & 0xFFFFFFFFFFFFFULL);
    return dr.d;
}

double __subdf3(double a, double b)
{
    du db_u = {b};
    db_u.u ^= 0x8000000000000000ULL;
    return __adddf3(a, db_u.d);
}

double __muldf3(double a, double b)
{
    du da = {a}, db = {b}, dr;
    int sign = D_SIGN(da.u) ^ D_SIGN(db.u);
    int ea = D_EXP(da.u), eb = D_EXP(db.u);

    if (ea == 0 || eb == 0) { dr.u = (unsigned long long)sign << 63; return dr.d; }
    if (ea == 0x7FF || eb == 0x7FF) { dr.u = ((unsigned long long)sign << 63) | 0x7FF0000000000000ULL; return dr.d; }

    unsigned long long ma = D_MANT(da.u) | 0x10000000000000ULL; // 53 bits
    unsigned long long mb = D_MANT(db.u) | 0x10000000000000ULL;

    int er = ea + eb - 1023;

    // Split each 53-bit mantissa into two 27/26-bit halves
    unsigned long long a_hi = ma >> 26;  // 27 bits
    unsigned long long a_lo = ma & 0x3FFFFFFULL; // 26 bits
    unsigned long long b_hi = mb >> 26;
    unsigned long long b_lo = mb & 0x3FFFFFFULL;

    // Partial products (each fits in 64 bits)
    unsigned long long pp_hh = a_hi * b_hi;   // ~54 bits
    unsigned long long pp_hl = a_hi * b_lo;   // ~53 bits
    unsigned long long pp_lh = a_lo * b_hi;   // ~53 bits
    // pp_ll = a_lo * b_lo;  // not needed for top 53 bits

    // Combine: result = pp_hh << 52 + (pp_hl + pp_lh) << 26 + pp_ll
    // We need the top 54 bits. pp_hh gives us those, adjusted by the cross terms.
    unsigned long long cross = pp_hl + pp_lh;
    unsigned long long result = pp_hh + (cross >> 26);

    // result should have ~54 significant bits (bit 53 or 54 set)
    // Normalize to have bit 52 as the implicit bit position
    if (result & (1ULL << 53)) {
        result >>= 1;
        er++;
    }
    // result now has bit 52 set (the implicit 1)

    if (er <= 0) { dr.u = (unsigned long long)sign << 63; return dr.d; }
    if (er >= 0x7FF) { dr.u = ((unsigned long long)sign << 63) | 0x7FF0000000000000ULL; return dr.d; }

    dr.u = ((unsigned long long)sign << 63) | ((unsigned long long)er << 52) | (result & 0xFFFFFFFFFFFFFULL);
    return dr.d;
}

double __divdf3(double a, double b)
{
    du da = {a}, db = {b}, dr;
    int sign = D_SIGN(da.u) ^ D_SIGN(db.u);
    int ea = D_EXP(da.u), eb = D_EXP(db.u);

    if (ea == 0) { dr.u = (unsigned long long)sign << 63; return dr.d; }
    if (eb == 0) { dr.u = ((unsigned long long)sign << 63) | 0x7FF0000000000000ULL; return dr.d; }

    unsigned long long ma = D_MANT(da.u) | 0x10000000000000ULL;
    unsigned long long mb = D_MANT(db.u) | 0x10000000000000ULL;

    int er = ea - eb + 1023;

    // Shift dividend left to get precision, then divide
    // ma has 53 bits. We want 53 bits of quotient.
    // Divide (ma << 53) / mb, but that would overflow 128 bits.
    // Instead do iterative long division.
    unsigned long long quot = 0;
    unsigned long long rem = ma;
    for (int i = 52; i >= 0; i--) {
        rem <<= 1;
        if (rem >= mb) {
            rem -= mb;
            quot |= (1ULL << i);
        }
    }

    // Normalize
    if (quot & 0x20000000000000ULL) { quot >>= 1; er++; }
    while (quot && !(quot & 0x10000000000000ULL)) { quot <<= 1; er--; }

    if (er <= 0) { dr.u = (unsigned long long)sign << 63; return dr.d; }
    if (er >= 0x7FF) { dr.u = ((unsigned long long)sign << 63) | 0x7FF0000000000000ULL; return dr.d; }

    dr.u = ((unsigned long long)sign << 63) | ((unsigned long long)er << 52) | (quot & 0xFFFFFFFFFFFFFULL);
    return dr.d;
}

// int to double
double __floatsidf(int a)
{
    du dr;
    if (a == 0) { dr.u = 0; return dr.d; }
    unsigned int sign = 0;
    unsigned long long val;
    if (a < 0) { sign = 1; val = (unsigned long long)(unsigned int)(-(long long)a); }
    else val = (unsigned long long)(unsigned int)a;

    int exp = 1023 + 52;
    while (val & ~0x1FFFFFFFFFFFFFULL) { val >>= 1; exp++; }
    while (!(val & 0x10000000000000ULL)) { val <<= 1; exp--; }

    dr.u = ((unsigned long long)sign << 63) | ((unsigned long long)exp << 52) | (val & 0xFFFFFFFFFFFFFULL);
    return dr.d;
}

// float <-> double conversions
double __extendsfdf2(float a)
{
    fu fa = {a};
    du dr;
    unsigned int sign = F_SIGN(fa.u);
    int exp = F_EXP(fa.u);
    unsigned int mant = F_MANT(fa.u);

    if (exp == 0 && mant == 0) { dr.u = (unsigned long long)sign << 63; return dr.d; }
    if (exp == 0xFF) { dr.u = ((unsigned long long)sign << 63) | 0x7FF0000000000000ULL | ((unsigned long long)mant << 29); return dr.d; }

    int dexp = exp - 127 + 1023;
    dr.u = ((unsigned long long)sign << 63) | ((unsigned long long)dexp << 52) | ((unsigned long long)mant << 29);
    return dr.d;
}

float __truncdfsf2(double a)
{
    du da = {a};
    fu fr;
    unsigned int sign = (unsigned int)(da.u >> 63);
    int dexp = D_EXP(da.u);
    unsigned long long dmant = D_MANT(da.u);

    if (dexp == 0 && dmant == 0) { fr.u = sign << 31; return fr.f; }
    if (dexp == 0x7FF) { fr.u = (sign << 31) | 0x7F800000 | (unsigned int)(dmant >> 29); return fr.f; }

    int fexp = dexp - 1023 + 127;
    if (fexp <= 0) { fr.u = sign << 31; return fr.f; }
    if (fexp >= 0xFF) { fr.u = (sign << 31) | 0x7F800000; return fr.f; }

    fr.u = (sign << 31) | ((unsigned int)fexp << 23) | (unsigned int)(dmant >> 29);
    return fr.f;
}

// double compare (returns <0 if a<b, 0 if a==b, >0 if a>b)
int __ltdf2(double a, double b)
{
    du da = {a}, db = {b};
    int sa = (int)(da.u >> 63), sb = (int)(db.u >> 63);
    if ((da.u & 0x7FFFFFFFFFFFFFFFULL) == 0 && (db.u & 0x7FFFFFFFFFFFFFFFULL) == 0) return 0;
    if (sa != sb) return sa ? -1 : 1;
    if (sa) {
        if (da.u > db.u) return -1;
        if (da.u < db.u) return 1;
        return 0;
    } else {
        if (da.u < db.u) return -1;
        if (da.u > db.u) return 1;
        return 0;
    }
}
