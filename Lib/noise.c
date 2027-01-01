/**
@brief   ノイズ関数用ライブラリ（2次元の古典的な勾配ノイズ（Perlin noise））
@file
@author  Fumi.Iseki (C)

アルゴリズムと参照元は noise.h を参照．
*/

#include "noise.h"
#include <math.h>


////////////////////////////////////////////////////////////////////////////////////////////////
// SplitMix64
//

/**
void  splitmix64_init(SplitMix64* sm, uint64_t seed)

SplitMix64 を seed で初期化する．全ての seed（0 を含む）が有効．

@param[out] sm    乱数の状態．NULL なら何もしない
@param      seed  乱数の種
*/
void  splitmix64_init(SplitMix64* sm, uint64_t seed)
{
    if (sm==NULL) return;
    sm->state = seed;
}


/**
uint64_t  splitmix64_next(SplitMix64* sm)

SplitMix64 の次の 64bit の値を返す．状態に定数 0x9e3779b97f4a7c15 を加え，その値を混合したものを出力する．
周期は 2^64．sm が NULL の場合は 0 を返す．

@param[in,out] sm  乱数の状態
@return 64bit の乱数
*/
uint64_t  splitmix64_next(SplitMix64* sm)
{
    uint64_t z;

    if (sm==NULL) return 0;

    sm->state += UINT64_C(0x9e3779b97f4a7c15);
    z = sm->state;
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}


/**
uint32_t  splitmix64_next32(SplitMix64* sm)

SplitMix64 の次の値の上位 32bit を返す．sm が NULL の場合は 0 を返す．

@param[in,out] sm  乱数の状態
@return 32bit の乱数
*/
uint32_t  splitmix64_next32(SplitMix64* sm)
{
    return (uint32_t)(splitmix64_next(sm) >> 32);
}


/**
uint32_t  splitmix64_bounded(SplitMix64* sm, uint32_t n)

0～n-1 の一様な整数を返す．剰余の偏りは棄却法で取り除く（2^32 を n で割った余りの数だけ小さい値を棄却する）．
sm が NULL の場合，及び n が 0 の場合は 0 を返す（エラー時の規約．状態は変更しない）．
NULL の sm からは常に 0 が得られるので，検査しないと棄却が終わらない．

@param[in,out] sm  乱数の状態
@param         n   乱数の範囲
@return 0～n-1 の乱数
*/
uint32_t  splitmix64_bounded(SplitMix64* sm, uint32_t n)
{
    uint32_t r, threshold;

    if (sm==NULL || n==0) return 0;

    threshold = (uint32_t)(0u - n) % n;      // = 2^32 mod n
    do {
        r = splitmix64_next32(sm);
    } while (r<threshold);
    return r % n;
}



////////////////////////////////////////////////////////////////////////////////////////////////
// 2D Perlin noise
//

/**
int  perlin_noise2d_init(PerlinNoise2D* pn, uint64_t seed)

2次元 Perlin noise の勾配と順列の表を seed から作る．確保は行わない．

表の作り方（この順序で SplitMix64 の値を消費する）
<ul>
<li>勾配: 添字 0 から 255 の順に，次の値の上位 32bit から 2つの整数 gx = (r>>23)-256，gy = (r2>>23)-256（-256～255）を
  作り，0 < gx^2+gy^2 <= 256^2 の場合に採用する（円の内側による棄却．ゼロ長のベクトルは使わない）．
  採用したベクトルを sqrt() で正規化する（sqrt() と除算は IEEE 754 で正しく丸められるので，表はビット単位で同じになる）．</li>
<li>順列: 0～255 を並べた後，i=255 から 1 まで，j = splitmix64_bounded(i+1) と i を入れ替える（Fisher-Yates）．</li>
<li>perm[256～511] は perm[0～255] の複写．</li>
</ul>

@param  pn    初期化する状態．
@param  seed  seed（0 を含む全ての値が有効）．

@retval JBXL_NORMAL     成功．
@retval JBXL_ARGS_ERROR pn が NULL．
*/
int  perlin_noise2d_init(PerlinNoise2D* pn, uint64_t seed)
{
    SplitMix64 sm;
    int i;

    if (pn==NULL) return JBXL_ARGS_ERROR;

    memset(pn, 0, sizeof(PerlinNoise2D));
    pn->seed = seed;
    splitmix64_init(&sm, seed);

    for (i=0; i<PERLIN_NOISE_TABLE_SIZE; i++) {
        long gx, gy, ln;
        double len;
        do {
            gx = (long)(splitmix64_next32(&sm) >> 23) - 256;
            gy = (long)(splitmix64_next32(&sm) >> 23) - 256;
            ln = gx*gx + gy*gy;
        } while (ln==0 || ln>256L*256L);
        len = sqrt((double)ln);
        pn->grad[i][0] = (double)gx/len;
        pn->grad[i][1] = (double)gy/len;
    }

    for (i=0; i<PERLIN_NOISE_TABLE_SIZE; i++) pn->perm[i] = i;
    for (i=PERLIN_NOISE_TABLE_SIZE-1; i>0; i--) {
        int j = (int)splitmix64_bounded(&sm, (uint32_t)(i+1));
        int k = pn->perm[i];
        pn->perm[i] = pn->perm[j];
        pn->perm[j] = k;
    }
    for (i=0; i<PERLIN_NOISE_TABLE_SIZE; i++) pn->perm[PERLIN_NOISE_TABLE_SIZE+i] = pn->perm[i];

    pn->state = JBXL_NORMAL;
    return JBXL_NORMAL;
}


/// 座標 v の格子の添字（0～255）と格子内の位置（0<=f<1）．v は有限であること．
/// floor() と fmod() は正確に計算されるので，大きな座標や負の座標でも添字は範囲内になる．
/// v が負で 0 に極めて近い場合（例えば -1e-17）は floor(v)=-1 で，v-floor(v) が丸めで 1.0 になる．
/// 格子の右端（f=1）は次の格子の左端（f=0）と同じ点なので，添字を次の格子に進めて f=0 とする（256 で繰り返す）．
static void  perlin_lattice(double v, int* idx, double* frc)
{
    double fl = floor(v);
    double md = fmod(fl, (double)PERLIN_NOISE_TABLE_SIZE);       // -255～255（整数値）
    if (md<0.0) md += (double)PERLIN_NOISE_TABLE_SIZE;
    *idx = (int)md;
    if (*idx<0 || *idx>=PERLIN_NOISE_TABLE_SIZE) *idx = 0;        // 念のため
    *frc = v - fl;
    if (*frc>=1.0) {                                             // 丸めで右端になった
        *idx = (*idx + 1) & (PERLIN_NOISE_TABLE_SIZE - 1);
        *frc = 0.0;
    }
    else if (!(*frc>=0.0)) *frc = 0.0;                           // 念のため（起こらない）
}


/**
double  perlin_noise2d(const PerlinNoise2D* pn, double x, double y)

座標 (x, y) の2次元 Perlin noise の値を返す（古典的な勾配ノイズ）．

<ul>
<li>格子点 (i, j) の勾配は grad[perm[perm[i]+j]]．格子は 256 で繰り返す．</li>
<li>格子点からの相対位置と勾配の内積を，補間曲線 s(t) = t*t*(3-2t)（古典的な Perlin noise の3次曲線．改良 Perlin noise の
  5次曲線ではない）で X，Y の順に線形補間する．</li>
<li>値は符号付きで，およそ -0.71～0.71（単位長さの勾配の場合の理論上の最大値は sqrt(2)/2）．格子点では 0．</li>
<li>x, y が有限でない場合，及び pn が NULL または初期化されていない場合は 0.0 を返す．</li>
<li>演算は double で行う．同じ表で同じ座標なら，IEEE 754 の double の演算が同じ処理系では同じ値になる
  （x87 の拡張精度や FMA の縮約等により，処理系間で最下位のビットが異なる可能性はある）．</li>
</ul>

@param  pn  初期化した PerlinNoise2D
@param  x   X 座標
@param  y   Y 座標
@return ノイズの値
*/
double  perlin_noise2d(const PerlinNoise2D* pn, double x, double y)
{
    int    ix0, iy0, ix1, iy1;
    double fx0, fy0, fx1, fy1, sx, sy;
    const double* g;
    double u, v, a, b;

    if (pn==NULL || pn->state!=JBXL_NORMAL) return 0.0;
    if (!isfinite(x) || !isfinite(y)) return 0.0;

    perlin_lattice(x, &ix0, &fx0);
    perlin_lattice(y, &iy0, &fy0);
    ix1 = (ix0 + 1) & (PERLIN_NOISE_TABLE_SIZE - 1);
    iy1 = (iy0 + 1) & (PERLIN_NOISE_TABLE_SIZE - 1);
    fx1 = fx0 - 1.0;
    fy1 = fy0 - 1.0;

    sx = fx0*fx0*(3.0 - 2.0*fx0);
    sy = fy0*fy0*(3.0 - 2.0*fy0);

    g = pn->grad[pn->perm[pn->perm[ix0] + iy0]];
    u = fx0*g[0] + fy0*g[1];
    g = pn->grad[pn->perm[pn->perm[ix1] + iy0]];
    v = fx1*g[0] + fy0*g[1];
    a = u + sx*(v - u);

    g = pn->grad[pn->perm[pn->perm[ix0] + iy1]];
    u = fx0*g[0] + fy1*g[1];
    g = pn->grad[pn->perm[pn->perm[ix1] + iy1]];
    v = fx1*g[0] + fy1*g[1];
    b = u + sx*(v - u);

    return a + sy*(b - a);
}


/**
double  perlin_turbulence2d(const PerlinNoise2D* pn, double x, double y, double freq)

周波数 f = freq, freq/2, freq/4, ...（f>=1 の間）について perlin_noise2d(f*x, f*y)/f を加えた値を返す．
例えば freq=2 の場合は N(2x,2y)/2 + N(x,y)．絶対値は取らない（符号付き）．

freq が 1 未満または有限でない場合は 0.0 を返す（加える項がない）．freq は最大でも約 1024 項になる．
pn が NULL または初期化されていない場合は 0.0 を返す．

@param  pn    初期化した PerlinNoise2D
@param  x     X 座標
@param  y     Y 座標
@param  freq  最大の周波数
@return 加えた値
*/
double  perlin_turbulence2d(const PerlinNoise2D* pn, double x, double y, double freq)
{
    double t = 0.0;

    if (pn==NULL || pn->state!=JBXL_NORMAL) return 0.0;
    if (!isfinite(freq)) return 0.0;

    for (; freq>=1.0; freq*=0.5) {
        t += perlin_noise2d(pn, freq*x, freq*y)/freq;
    }
    return t;
}
