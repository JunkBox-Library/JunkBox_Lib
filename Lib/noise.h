#ifndef  __JBXL_NOISE_H_
#define  __JBXL_NOISE_H_

/**
@brief   ノイズ関数用ライブラリ ヘッダ（2次元の古典的な勾配ノイズ（Perlin noise））
@file    noise.h
@author  Fumi.Iseki (C)

古典的な Perlin noise（Ken Perlin, "An Image Synthesizer", SIGGRAPH 1985 の勾配ノイズ）のアルゴリズムを
基にした独自の実装．状態（勾配と順列の表）は構造体に持ち，初期化は明示的に行う．global な rand()/srand() は使わない．

Second Life Viewer の noise.h（https://github.com/secondlife/viewer, commit c52f3f03fe68781f0bf45573faeffe91015af124，
LGPL-2.1-only）の noise2() と turbulence2() のアルゴリズム（3次の補間曲線，格子の勾配と順列の表，周波数を半分にして
加える turbulence）を参考にしたが，コードは流用していない．表の生成は独自の PRNG（SplitMix64）で行うので，
同じ seed でも Viewer（C ライブラリの rand() を使う）の表とは一致しない．
*/

#include "common.h"
#include "jbxl_state.h"
#include <stdint.h>


#define  PERLIN_NOISE_TABLE_SIZE    256     ///< 勾配と順列の表の大きさ（格子は 256 で繰り返す）


/**
SplitMix64 の擬似乱数生成器の状態．

<ul>
<li>アルゴリズム: SplitMix64（G. L. Steele, D. Lea, C. H. Flood, "Fast Splittable Pseudorandom Number Generators",
  OOPSLA 2014．定数は Sebastiano Vigna の公開ドメインの参照実装（splitmix64.c）と同じ）．</li>
<li>状態は 64bit．全ての seed（0 を含む）が有効で，周期は 2^64．</li>
<li>符号なし固定幅整数のみで計算するので，同じ seed からはプラットフォームによらず同じ系列になる．</li>
<li>暗号用途（鍵，トークン，パスワード等）には使わないこと．出力から状態を容易に推定できる．</li>
<li>状態は splitmix64_init() で初期化してから使うこと．初期化していない自動変数の任意の内容は検出できない
  （どの値も有効な状態として扱われる）．</li>
</ul>

NULL の扱い（全ての API で共通）: sm が NULL の場合は何もせず，値を返す関数は 0 を返す．0 は正常な出力にも
現れるので，NULL を渡さないことは呼び出し側で保証すること．
*/
typedef struct _jbxl_splitmix64
{
    uint64_t  state;
} SplitMix64;


/**
2次元の古典的な勾配ノイズ（Perlin noise）の状態．perlin_noise2d_init() で初期化してから使うこと．
state が JBXL_NORMAL でない場合は未初期化として扱うが，初期化していない自動変数の任意の内容を確実に検出できるわけではない．
初期化後の状態は読み出しのみで使用されるので，複数のスレッドから同時に参照してよい（変更する場合を除く）．

NULL の扱い: perlin_noise2d_init() は JBXL_ARGS_ERROR を返す．perlin_noise2d() と perlin_turbulence2d() は 0.0 を返す．
*/
typedef struct _jbxl_perlin_noise2d
{
    uint64_t  seed;                                     ///< 初期化に使った seed
    int       perm[PERLIN_NOISE_TABLE_SIZE*2];          ///< 順列（0～255）．後半は前半の複写
    double    grad[PERLIN_NOISE_TABLE_SIZE][2];         ///< 単位長さの勾配ベクトル
    int       state;                                    ///< 初期化済みなら JBXL_NORMAL
} PerlinNoise2D;


void      splitmix64_init(SplitMix64* sm, uint64_t seed);                       ///< SplitMix64 を seed で初期化する
uint64_t  splitmix64_next(SplitMix64* sm);                                      ///< SplitMix64 の次の 64bit の値
uint32_t  splitmix64_next32(SplitMix64* sm);                                    ///< SplitMix64 の次の値の上位 32bit
uint32_t  splitmix64_bounded(SplitMix64* sm, uint32_t n);                       ///< 0～n-1 の一様な整数（偏りなし）

int       perlin_noise2d_init(PerlinNoise2D* pn, uint64_t seed);                ///< 2次元 Perlin noise の表を seed から作る
double    perlin_noise2d(const PerlinNoise2D* pn, double x, double y);          ///< 2次元 Perlin noise の値（符号付き）
double    perlin_turbulence2d(const PerlinNoise2D* pn, double x, double y, double freq);  ///< 周波数 freq から 1 まで半分ずつ加えたノイズ


#endif
