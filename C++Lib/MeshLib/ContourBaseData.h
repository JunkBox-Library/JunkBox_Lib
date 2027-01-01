#ifndef  __JBXL_CONTOUR_BASE_H_
#define  __JBXL_CONTOUR_BASE_H_

/**
@brief    三角形ポリゴンの頂点，法線，UV，インデックス，スキンの重みとジョイントを保持する基本データのクラス定義
@file     ContourBaseData.h


3D Contour（3角ポリゴン）用基本データ

*/

#include <vector>
#include <algorithm>
#include <climits>
#include <type_traits>

#include "Vector.h"
#include "Rotation.h"
#include "AffineTrans.h"
#include "buffer.h"
#include "jbxl_state.h"


namespace  jbxl {


class   ContourTriIndex;
class   ContourTriData;
class   TriPolygonData;

class   ContourBaseData;

class   SkinJointData;


typedef std::vector<Vector<double> >   CONTOUR_VECTOR_ARRAY;
typedef std::vector<Vector<float> >    CONTOUR_VECTOR_ARRAY32;
typedef std::vector<ContourTriIndex>   CONTOUR_TRIINDX_ARRAY;
typedef std::vector<ContourTriData>    CONTOUR_TRIDATA_ARRAY;



///////////////////////////////////////////////////////////////////////////////////////////////
// Index of Triangle Polygon Data
//    ContourTriData を設定するためのインデックス
//

/// 三角形ポリゴンの，頂点，法線，UV マップの番号．ContourTriData を作るために使う．
class  ContourTriIndex
{
public:
    int  v1,  v2,  v3;  ///< Vertex/Weight Index
    int  n1,  n2,  n3;  ///< Normal Index
    int uv1, uv2, uv3;  ///< UVmap  Index

public:
    ContourTriIndex(int w1=0,int w2=0,int w3=0,int m1=0,int m2=0,int m3=0) { init(w1,w2,w3,m1,m2,m3);}
    virtual ~ContourTriIndex(void) {}

    void init(int w1=0,int w2=0,int w3=0,int m1=0,int m2=0,int m3=0,int u1=0,int u2=0,int u3=0) { set(w1,w2,w3,m1,m2,m3,u1,u2,u3);}   ///< 番号を設定する．set() と同じ
    void set (int w1=0,int w2=0,int w3=0,int m1=0,int m2=0,int m3=0,int u1=0,int u2=0,int u3=0);   ///< 頂点（w），法線（m），UV（u）の番号を設定する
    void mlt_set(int d1=0,int d2=0,int d3=0);   ///< 頂点，法線，UV に同じ番号を設定する

public:
    /// coords の v1，v2，v3 番目の点が作る三角形の，正規化した法線を返す．番号の範囲は検査しない．
    Vector<double> SurfaceNormal(CONTOUR_VECTOR_ARRAY* coords) {
        Vector<double> normal = NewellMethod<double>((*coords)[v1],(*coords)[v2],(*coords)[v3]);
        return normal.normalize();
    }

    /// coords の v1，v2，v3 番目の点が作る三角形の，正規化した法線を返す．番号の範囲は検査しない．
    Vector<float> SurfaceNormal(CONTOUR_VECTOR_ARRAY32* coords) {
        Vector<float> normal = NewellMethod<float>((*coords)[v1], (*coords)[v2], (*coords)[v3]);
        return normal.normalize();
    }
};


///////////////////////////////////////////////////////////////////////////////////////////////
// Triangle Contour Data
//    ContourTriIndex をインデックスとした 3角ポリゴンデータ
//    ex.) tri_data.v1 = coords[tri_indx.v1];
//    注)  OpenSimulator の Prim, Sculpt Prim の解析に使用する．Weight は扱わない．

/// 三角形ポリゴン 1枚のデータ．重みは扱わない．
class  ContourTriData
{
public:
    int contourNum;

    Vector<double>   v1,  v2,  v3;
    Vector<double>   n1,  n2,  n3;
    UVMap<double>    uv1, uv2, uv3;
    //ArrayParam<int>  w1,  w2,  w3;

public:
    ContourTriData(int n = 0) { init(); contourNum = n;}
    virtual ~ContourTriData(void) { free();}

    void  init(void);   ///< 全てのデータを 0 にする
    void  free(void);

public:
    void  execScale(double x, double y, double z);   ///< 頂点を拡大縮小する．法線は変更しない
    void  execShift(double x, double y, double z) { Vector<double> m(x, y, z); v1 = v1 + m; v2 = v2 + m; v3 = v3 + m;}   ///< 頂点を平行移動する
    void  execRotate(Quaternion<double> q);   ///< 頂点と法線を回転する
    void  ComputeTriNormal() { Vector<double> nv = NewellMethod(v1, v2, v3); nv.normalize(); n1 = n2 = n3 = nv;}   ///< 3頂点から法線を計算して，n1，n2，n3 に設定する
};


//////////////////////////////////////////////////////////////////////////////////////
//  Triangle Polygon Data
//      ContourTriData の別表現
//

/// 三角形ポリゴン 1枚のデータ．ContourTriData の配列による表現で，重みも持つ．
class  TriPolygonData
{
public:
    int                 polygonNum;     ///< ポリゴン番号
    bool                has_normal;     ///< 配列データの場合，一番最初のデータが値を持っていれば十分である．
    bool                has_texcrd;     ///< 配列データの場合，一番最初のデータが値を持っていれば十分である．
    bool                has_weight;     ///< 配列データの場合，一番最初のデータが値を持っていれば十分である．

    Vector<double>      vertex[3];
    Vector<double>      normal[3];
    UVMap<double>       texcrd[3];
    ArrayParam<int>     weight[3];

public:
    TriPolygonData(void) { init();}
    virtual ~TriPolygonData(void) { free();}

    void  init(void);
    void  free(void);   ///< 重みの領域を解放して，初期状態に戻す
    bool  dup(const TriPolygonData& a);     ///< 新しい領域に複製する．既に持っている weight の領域は解放しない (所有している場合は先に free())．

public:
    void  execScale(Vector<double> scale);   ///< 頂点を拡大縮小する．法線は変更しない
    void  execShift(Vector<double> shift);   ///< 頂点を平行移動する
    void  execRotate(Quaternion<double> quat);   ///< 頂点と法線を回転する
    void  ComputeTriNormal() { Vector<double> nv = NewellMethod(vertex[0], vertex[1], vertex[2]); nv.normalize(); normal[0] = normal[1] = normal[2] = nv;}   ///< 3頂点から法線を計算して，normal[] に設定する
};


TriPolygonData*  dupTriPolygonData(TriPolygonData* data, int num);
TriPolygonData*  joinTriPolygonData(TriPolygonData*& first, int num_f, TriPolygonData*& next, int num_n);

/// new した TriPolygonData 1個を解放し，ポインタを NULL にする．配列（new[]）には，要素数 n を渡す方を使う．
inline void   freeTriPolygonData(TriPolygonData*& tridata) { if(tridata!=NULL){ tridata->free(); delete tridata; tridata = NULL;}}
void   freeTriPolygonData(TriPolygonData*& tridata, int n);



//////////////////////////////////////////////////////////////////////////////////////
// Contour Base Data (インデックス化されたデータ)
//      ContourTriIndex +  ContourTriData
//

/// インデックス化したポリゴンのデータ．
class  ContourBaseData
{
public:
    int     num_index;           ///< インデックスの数．(index の要素数）
    int     num_data;            ///< データ数．（vertex, normal, texcrd, weight の要素数）
    int     vcount;              ///< ポリゴンの頂点数．通常は3

    int*             index;      ///< インデックスデータ
    Vector<double>*  vertex;     ///< 頂点データ       vertex[index[0]], vertex[index[1]], vertex[index[2]], ... の順に並ぶ
    Vector<double>*  normal;     ///< 法線ベクトル     normal[index[0]], normal[index[1]], normal[index[2]], ... の順に並ぶ
    UVMap<double>*   texcrd;     ///< テクスチャマップ texcrd[index[0]], texcrd[index[1]], texcrd[index[2]], ... の順に並ぶ
    ArrayParam<int>* weight;     ///< Skin の Weight   weight[index[0]], weight[index[1]], weight[index[2]], ... の順に並ぶ

public:
    ContourBaseData(int idx=0, int num=0) { init(idx, num);}
    virtual ~ContourBaseData(void) { free();}

    void  init(int idx=0, int num=0);   ///< インデックス数とデータ数を設定し，配列を NULL にする．領域は確保も解放もしない（確保は getm()）
    void  free(void);   ///< 全ての配列を解放して，空の状態に戻す
    bool  getm(void);                       ///< num_index, num_data 分の領域を確保する．既に持っている領域は解放しない．
    bool  dup(const ContourBaseData& a);    ///< 新しい領域に複製する．既に持っている領域は解放しない (所有している場合は先に free())．

public:
    void  execScale(Vector<double> scale);   ///< 全ての頂点を拡大縮小する．法線は変更しない
    void  execShift(Vector<double> shift);   ///< 全ての頂点を平行移動する
    void  execRotate(Quaternion<double> quat);   ///< 全ての頂点と法線を回転する
};


/// new した ContourBaseData を解放し，ポインタを NULL にする．
inline void  freeContourBaseData(ContourBaseData*& contour) { if(contour!=NULL){ contour->free(); delete contour; contour = NULL;}}



//////////////////////////////////////////////////////////////////////////////////////
// SkinJointData

/// スキンメッシュの，ジョイントの名前とバインド行列のデータ．デストラクタは解放しない．free() で解放する．
class  SkinJointData
{
public:
    int     num_joints;                     ///< Jointの数．
    double  pelvis_offset;

    AffineTrans<double>* inverse_bind;
    AffineTrans<double>* alt_inverse_bind;
    AffineTrans<double>  bind_shape;
    ArrayParam<char*>    joint_names;       ///< Joint名の配列．

public:
    SkinJointData(int num=0) { init(num);}
    virtual ~SkinJointData(void) { }

    void  init(int num=0);   ///< num 個のジョイントの領域を確保する．配列は解放しないので，再利用する場合は先に free() する
    void  free(void);   ///< 全ての領域を解放する．再利用する場合は init() を呼ぶ
};



/// (x, y, z) の単位方向を (ux, uy, uz) に返す．最大の成分で割ってから長さを求めるので，極小・極大の値でもアンダーフロー・オーバーフローしない．
/// 各成分が有限であることを先に確認する (std::max() は NaN を伝播しない場合がある)．零ベクトル，有限でない値の場合は false (出力は変更しない)．
inline bool  _unit_direction(double x, double y, double z, double& ux, double& uy, double& uz)
{
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    double mx = (std::max)(fabs(x), (std::max)(fabs(y), fabs(z)));
    if (!(mx>0.0)) return false;
    double ax = x/mx, ay = y/mx, az = z/mx;
    double ln = sqrt(ax*ax + ay*ay + az*az);        // 1 以上 sqrt(3) 以下
    double rx = ax/ln, ry = ay/ln, rz = az/ln;
    if (!std::isfinite(rx) || !std::isfinite(ry) || !std::isfinite(rz)) return false;
    ux = rx; uy = ry; uz = rz;
    return true;
}


/**
<code>template &lt;typename T&gt; int  FillZeroGridNormals(std::vector&lt;Vector&lt;T&gt; &gt;&amp; normals, int xs, int ys, int offset=0, int* invalid=NULL)</code>

格子状に並んだ頂点 (xs x ys 個．行優先で normals[offset] から) の法線のうち，零ベクトルのもの (面積 0 の面にしか使われない頂点，
面の法線が打ち消し合った頂点等で，Vector::normalize() が零ベクトルにしたもの) を，格子で隣接する (8近傍) 頂点の法線の単位方向の和の
方向 (単位ベクトル) で補う．補った頂点も次の段階で隣接する頂点の補いに使う (零でない全ての頂点から同時に広げる幅優先．各段階の
補いは前の段階までの値だけから求めて一括して反映するので，結果は頂点を調べる順序に依らない)．零でない法線は変更しない．@n
格子全体が 1つの滑らかな曲面である場合 (スカルプト，地形) に使う．面の向きの異なる (スムージングの境界がある) 格子には使わない．@n
T は浮動小数点型 (float，double 等) に限る．

計算量：各段階で調べるのは，前の段階で補った頂点に隣接する零ベクトルの頂点だけ (最初の段階は零でない頂点に隣接する頂点) で，
同じ段階で重複して調べない．頂点を調べ直すのは隣接する頂点が補われた時だけで，隣接する頂点は高々 8個，各頂点は一度しか補われないので，
各頂点を調べる回数は高々 9回 (1回の調べは高々 8個の隣接)．したがって時間は格子の頂点数に比例する．作業領域は頂点数に比例し，
最初に全て確保する (確保の失敗は JBXL_MALLOC_ERROR で，法線は変更しない)．

有限でない成分を持つ法線は，零でない法線として変更せず，隣接する頂点の補いにも使わない (数を *invalid に返す)．

@param  normals  法線の配列．
@param  xs       格子の大きさ（X 方向の頂点数）．
@param  ys       格子の大きさ（Y 方向の頂点数）．
@param  offset   格子の先頭の要素の位置．
@param[out] invalid  有限でない成分を持つ法線の数．NULL なら返さない．

@retval 0以上  補えなかった頂点の数 (隣接する頂点の法線が全て零，又は単位方向の和が打ち消し合う場合．格子全体が 1点に縮退している等)．
@retval JBXL_ARGS_ERROR    引数が不正 (xs，ys が 0以下，offset が負，頂点数が int の範囲を超える，配列の範囲外)．法線は変更しない．
@retval JBXL_MALLOC_ERROR  作業領域の確保に失敗．法線は変更しない．
*/
template <typename T> int  FillZeroGridNormals(std::vector<Vector<T> >& normals, int xs, int ys, int offset=0, int* invalid=NULL)
{
    static_assert(std::is_floating_point<T>::value, "FillZeroGridNormals: T must be a floating point type");

    if (invalid!=NULL) *invalid = 0;
    if (xs<=0 || ys<=0 || offset<0 || (long long)xs*(long long)ys>(long long)INT_MAX) return JBXL_ARGS_ERROR;
    size_t num = (size_t)xs*(size_t)ys;
    if ((size_t)offset>normals.size() || num>normals.size()-(size_t)offset) return JBXL_ARGS_ERROR;
    const size_t base = (size_t)offset;

    enum { GN_VALID = 0, GN_ZERO = 1, GN_INVALID = 2 };
    std::vector<unsigned char> state;
    std::vector<int> stamp;                     // 頂点を候補に加えた段階 (同じ段階での重複を防ぐ)
    std::vector<int> cur, next, fill;
    std::vector<Vector<double> > fill_dir;
    try {
        state.assign(num, (unsigned char)GN_VALID);
        stamp.assign(num, -1);
        cur.reserve(num);  next.reserve(num);   // 以後の push_back は確保しない (途中で例外にならない)
        fill.reserve(num); fill_dir.reserve(num);
    }
    catch (...) {
        return JBXL_MALLOC_ERROR;
    }

    int nzero = 0, ninvalid = 0;
    for (size_t k=0; k<num; k++) {
        const Vector<T>& v = normals[base+k];
        double x = (double)v.x, y = (double)v.y, z = (double)v.z;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) { state[k] = GN_INVALID; ninvalid++;}
        else if (x==0.0 && y==0.0 && z==0.0) { state[k] = GN_ZERO; nzero++;}
    }
    if (invalid!=NULL) *invalid = ninvalid;
    if (nzero==0) return 0;

    // 最初の候補：零でない有効な頂点に隣接する零ベクトルの頂点
    for (size_t k=0; k<num; k++) {
        if (state[k]!=GN_ZERO) continue;
        int i = (int)(k%(size_t)xs), j = (int)(k/(size_t)xs);
        bool adj = false;
        for (int dj=-1; dj<=1 && !adj; dj++) {
            for (int di=-1; di<=1; di++) {
                int ii = i + di, jj = j + dj;
                if ((di==0 && dj==0) || ii<0 || ii>=xs || jj<0 || jj>=ys) continue;
                if (state[(size_t)jj*xs + ii]==GN_VALID) { adj = true; break;}
            }
        }
        if (adj) { cur.push_back((int)k); stamp[k] = 0;}
    }

    int round = 0;
    while (!cur.empty()) {
        fill.clear();
        fill_dir.clear();
        for (size_t c=0; c<cur.size(); c++) {
            size_t k = (size_t)cur[c];
            int i = (int)(k%(size_t)xs), j = (int)(k/(size_t)xs);
            // 近傍の有効な法線をそれぞれ単位方向にしてから加える (大きさの異なる法線でもアンダーフロー・オーバーフローしない)
            double sx = 0.0, sy = 0.0, sz = 0.0;
            int    cnt = 0;
            for (int dj=-1; dj<=1; dj++) {
                for (int di=-1; di<=1; di++) {
                    int ii = i + di, jj = j + dj;
                    if ((di==0 && dj==0) || ii<0 || ii>=xs || jj<0 || jj>=ys) continue;
                    size_t kk = (size_t)jj*xs + ii;
                    if (state[kk]!=GN_VALID) continue;
                    double ux, uy, uz;
                    if (!_unit_direction((double)normals[base+kk].x, (double)normals[base+kk].y, (double)normals[base+kk].z, ux, uy, uz)) continue;
                    sx += ux; sy += uy; sz += uz;
                    cnt++;
                }
            }
            // 和の長さが加えた単位ベクトルの数に比べて非常に小さい場合は，向きが打ち消し合っていて方向が定まらないので補わない
            // (隣接する頂点が補われた時に調べ直す)
            double ux, uy, uz;
            double len = sqrt(sx*sx + sy*sy + sz*sz);
            if (cnt>0 && len>1.0e-6*cnt && _unit_direction(sx, sy, sz, ux, uy, uz)) {
                fill.push_back((int)k);
                fill_dir.push_back(Vector<double>(ux, uy, uz));
            }
        }
        if (fill.empty()) break;            // これ以上補えない

        // 一括して反映し，補った頂点に隣接する零ベクトルの頂点を次の候補にする
        for (size_t f=0; f<fill.size(); f++) {
            size_t k = (size_t)fill[f];
            normals[base+k] = Vector<T>((T)fill_dir[f].x, (T)fill_dir[f].y, (T)fill_dir[f].z);
            normals[base+k].n = 1.0;
            state[k] = GN_VALID;
            nzero--;
        }
        round++;
        next.clear();
        for (size_t f=0; f<fill.size(); f++) {
            size_t k = (size_t)fill[f];
            int i = (int)(k%(size_t)xs), j = (int)(k/(size_t)xs);
            for (int dj=-1; dj<=1; dj++) {
                for (int di=-1; di<=1; di++) {
                    int ii = i + di, jj = j + dj;
                    if ((di==0 && dj==0) || ii<0 || ii>=xs || jj<0 || jj>=ys) continue;
                    size_t kk = (size_t)jj*xs + ii;
                    if (state[kk]!=GN_ZERO || stamp[kk]==round) continue;
                    stamp[kk] = round;
                    next.push_back((int)kk);
                }
            }
        }
        cur.swap(next);
    }
    return nzero;
}



}       // namespace

#endif
