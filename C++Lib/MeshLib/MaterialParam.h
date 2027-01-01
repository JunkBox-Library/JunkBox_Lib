#ifndef  __JBXL_MATERIAL_PARAM_H_
#define  __JBXL_MATERIAL_PARAM_H_

/**
@brief    テクスチャの名前，色，UV の変換，透明度と，マテリアルの光沢，発光，明るさなどを保持するクラスの定義
@file     MaterialParam.h

 Materialパラメータ
*/

#include "Vector.h"
#include "Rotation.h"
#include "buffer.h"

// アルファチャンネル モード
#define  MATERIAL_ALPHA_NONE            0
#define  MATERIAL_ALPHA_BLENDING        1
#define  MATERIAL_ALPHA_MASKING         2
#define  MATERIAL_ALPHA_EMISSIVE        3      // 未実装

// テクスチャのマッピング方法
#define  MATERIAL_MAPPING_DEFAULT       0
#define  MATERIAL_MAPPING_PLANAR        2
#define  MATERIAL_MAPPING_SPHERICAL     4      // 未実装
#define  MATERIAL_MAPPING_CYLINDRICAL   6      // 未実装

//
#define  MATERIAL_ATTR_LEN              24     // Base64 string len = 32

#define  MATERIAL_ATTR_COLOR_RED        0
#define  MATERIAL_ATTR_COLOR_GREEN      1
#define  MATERIAL_ATTR_COLOR_BLUE       2
#define  MATERIAL_ATTR_TRANSPARENT      3
#define  MATERIAL_ATTR_ALPHACUTOFF      4
#define  MATERIAL_ATTR_SHININESS        5
#define  MATERIAL_ATTR_GLOW             6
#define  MATERIAL_ATTR_BRIGHT           7
#define  MATERIAL_ATTR_LIGHT            8
#define  MATERIAL_ATTR_ALPHAMODE        9
#define  MATERIAL_ATTR_SPECEXP          10     // Glossiness (OpenSim Materials の SpecExp)
#define  MATERIAL_ATTR_ENVIRONMENT      11     // Environment (OpenSim Materials の EnvIntensity)
#define  MATERIAL_ATTR_AVATAR           12     // メッシュアバター（スキン付きメッシュ．人型以外も含む）のマテリアルなら 1．旧版では常に 0
#define  MATERIAL_ATTR_SHIFT_U          13     // short 2Byte
#define  MATERIAL_ATTR_SHIFT_V          15     // short 2Byte
#define  MATERIAL_ATTR_SCALE_U          17     // short 2Byte
#define  MATERIAL_ATTR_SCALE_V          19     // short 2Byte
#define  MATERIAL_ATTR_ROTATE           21     // short 2Byte
//
#define  MATERIAL_ATTR_OBJECT           23     //


namespace  jbxl {


//////////////////////////////////////////////////////////////////////////////////////
// TextureParam  テクスチャ用パラメータ
//

/// テクスチャ 1枚のパラメータ（名前，色，透過，UV マップの変換）．デストラクタは解放しない．free() で解放する．
class  TextureParam
{
private:
    Buffer   name;          ///< テクスチャ名
    double   color[4];      ///< RGBA

    bool     alphaChannel;  ///< テクスチャデータがアルファチャンネルを持っているかどうか．
    int      alphaMode;     ///< アルファチャンネルのモード
    double   alphaCutoff;   ///< アルファチャンネルの Cutoff値．alphaMode==MATERIAL_ALPHA_MASKING の場合に有効

    double   shiftU;        ///< UVマップのシフト  （U方向）
    double   shiftV;        ///< UVマップのシフト   (V方向)
    double   scaleU;        ///< UVマップのスケール (U方向)
    double   scaleV;        ///< UVマップのスケール (V方向)
    double   rotate;        ///< UVマップの回転

    bool     flipU;         ///< UVマップで U方向の反転を行うか
    bool     flipV;         ///< UVマップで V方向の反転を行うか

public:
    TextureParam(void) { init();}
    virtual ~TextureParam(void) {}

    void    init (void);   ///< 既定値（白，不透明，変換なし）にする．名前の領域は解放しない
    void    free (void);   ///< 名前の領域を解放する
    void    clear(void) { free(); init();}   ///< 名前を解放して，既定値に戻す

    void    dup(TextureParam m);   ///< m の独立した複製にする．既に持っている名前は解放しない

    bool    hasAlphaChannel(void) { return alphaChannel;}   ///< 画像データがアルファチャンネルを持つか
    bool    isSetTexture(void) { return (name.buf!=NULL);}   ///< テクスチャの名前が設定されているか
    bool    isSetColor  (void) { return (color[0]!=1.0 || color[1]!=1.0 || color[2]!=1.0 || color[3]!=1.0);}   ///< 色か透過が，既定値 (1,1,1,1) 以外か
    //bool    isSetAlpha  (void) { return (alphaChannel && (alphaMode==MATERIAL_ALPHA_BLENDING || alphaMode==MATERIAL_ALPHA_MASKING));}
    //bool    isSetParams (void) { return (isSetColor() || isSetAlpha());}

    bool    isSetShift  (void) { return (shiftU!=0.0 || shiftV!=0.0);}   ///< UV のシフトが設定されているか
    bool    isSetScale  (void) { return (scaleU!=1.0 || scaleV!=1.0);}   ///< UV のスケールが設定されているか
    bool    isSetRotate (void) { return (rotate!=0.0);}   ///< UV の回転が設定されているか

    void    setName(const char* nm) { free_Buffer(&name); if(nm!=NULL) name = make_Buffer_bystr(nm);}   ///< 名前を設定する．nm は複製する．NULL なら名前を消す
    char*   getName(void) { return (char*)name.buf;}   ///< 名前を返す．未設定なら NULL．禁 free
    void    addName(const char* nm) { if(nm!=NULL) cat_s2Buffer(nm, &name);}   ///< 名前の後ろに nm を付け加える

    void    setColor(double r, double g, double b, double a=1.0) { color[0] = r; color[1] = g; color[2] = b; color[3] = a;}   ///< 色と透過を設定する．a=1.0 で不透明
    void    setColor(double v, int c) { if(c<0) c = 0; else if(c>3) c = 3; color[c] = v;}   ///< 成分 c（0:R，1:G，2:B，3:A）を設定する．範囲外の c は 0 か 3 とみなす
    void    setShiftU(double u) { shiftU = u;}   ///< U 方向のシフト
    void    setShiftV(double v) { shiftV = v;}   ///< V 方向のシフト
    void    setScaleU(double u) { scaleU = u;}   ///< U 方向のスケール
    void    setScaleV(double v) { scaleV = v;}   ///< V 方向のスケール
    void    setRotate(double r) { rotate = r;}   ///< 回転角（ラジアン）
    void    setFlipU (bool f)   { flipU  = f;}   ///< U 方向の反転
    void    setFlipV (bool f)   { flipV  = f;}   ///< V 方向の反転
    void    setShift (double u, double v) { shiftU = u; shiftV = v;}   ///< U，V 方向のシフト
    void    setScale (double u, double v) { scaleU = u; scaleV = v;}   ///< U，V 方向のスケール

    void    setAlphaChannel(bool h)  { alphaChannel = h;}   ///< 画像データがアルファチャンネルを持つかを設定する
    void    setAlphaMode(int m)      { alphaMode    = m;}   ///< アルファのモード（MATERIAL_ALPHA_*）を設定する
    void    setAlphaCutoff(double m) { alphaCutoff  = m;}   ///< Cutoff の値を設定する．MATERIAL_ALPHA_MASKING の時に使う

    Vector<double> getColor(void) { return Vector<double>(color[0], color[1], color[2]);}   ///< R，G，B を返す．透過は含まない
    double  getColor(int c) { if(c<0) c = 0; else if(c>3) c = 3; return color[c];}   ///< 成分 c（0:R，1:G，2:B，3:A）を返す．範囲外の c は 0 か 3 とみなす
    double  getTransparent(void)  { return color[3];}   ///< 透過の値．1.0 で不透明
    double  getShiftU(void) { return shiftU;}   ///< U 方向のシフト
    double  getShiftV(void) { return shiftV;}   ///< V 方向のシフト
    double  getScaleU(void) { return scaleU;}   ///< U 方向のスケール
    double  getScaleV(void) { return scaleV;}   ///< V 方向のスケール
    double  getRotate(void) { return rotate;}   ///< 回転角（ラジアン）

    //bool    getAlphaChannel(void) { return alphaChannel;}
    /// アルファのモードを返す．透過 (getTransparent()) が 0.99 未満の場合は，設定に関わらず MATERIAL_ALPHA_BLENDING
    int     getAlphaMode(void)    { if (color[3]<0.99) return MATERIAL_ALPHA_BLENDING; else return alphaMode;}
    //int     getAlphaMode(void)    { return alphaMode;}
    double  getAlphaCutoff(void)  { return alphaCutoff;}   ///< Cutoff の値

    void    execTrans (UVMap<double>* uv, int n);    ///< Rotate -> Scale -> Shift
    void    execShift (UVMap<double>* uv, int n);   ///< uv の n 個にシフトを加える
    void    execScale (UVMap<double>* uv, int n);   ///< uv の n 個を，中心 (0.5, 0.5) の周りに拡大縮小する
    void    execRotate(UVMap<double>* uv, int n);   ///< uv の n 個を，中心 (0.5, 0.5) の周りに回転する

    void    execInvTrans (UVMap<double>* uv, int n); ///< Shift -> Scale -> Rotate
    void    execInvShift (UVMap<double>* uv, int n);   ///< execShift() の逆変換
    void    execInvScale (UVMap<double>* uv, int n);   ///< execScale() の逆変換．スケールが 0以下なら何もしない
    void    execInvRotate(UVMap<double>* uv, int n);   ///< execRotate() の逆変換

    void    execFlipU(UVMap<double>* uv, int n) { for(int i=0; i<n; i++) uv[i].u = 1.0 - uv[i].u;}   ///< uv の n 個の u を 1-u にする
    void    execFlipV(UVMap<double>* uv, int n) { for(int i=0; i<n; i++) uv[i].v = 1.0 - uv[i].v;}   ///< uv の n 個の v を 1-v にする

    void    printParam(FILE* fp);   ///< 内容を fp に出力する（デバッグ用）
};


bool  isSameTexture(TextureParam a, TextureParam b);     ///< compare texture ma,e and color



//////////////////////////////////////////////////////////////////////////////////////
// MaterialParam  マテリアル用パラメータ
//

/// 面 1つの材質．テクスチャ，Specular マップ，Bump マップと，輝きなどのパラメータを持つ．
/// デストラクタは解放しない．使い終わったら free() を呼ぶ．代入は名前の領域を共有するので，複製には dup() を使う．
class  MaterialParam
{
private:
    Buffer  paramstr;       ///< パラメータ文字列 (Base64文字列)

    char    kind;           ///< オブジェクトの種類．'O', 'T', 'G', 'E'
//    double  transparent;    ///< テクスチャのアルファチャンネルの係数．
    double  shininess;      ///< 輝き
    double  glow;           ///< 発光
    double  bright;         ///< 明るさ

    double  glossiness;     ///< 滑らかさ
    double  speclightexp;   ///< SpecularLightExponents
    double  environment;    ///< 環境光
    double  light;          ///< 周りを照らすライト
    bool    avatar;         ///< メッシュアバター（スキン付きメッシュ）のマテリアル．経験的な判定で，人型以外も含まれる

public:
    bool    enable;

    int     mapping;        ///< マッピング方法
    int     mflags;         ///< メディアフラグ
    int     others;         ///< その他のフラグ

    TextureParam  texture;  ///< テクスチャ
    TextureParam  specmap;  ///< Specular マップ テクスチャ
    TextureParam  bumpmap;  ///< Bumpmap テクスチャ

public:
    MaterialParam(void) { init();}
    virtual ~MaterialParam(void) {}

public:
    void    init (void);   ///< 既定値にする．名前などの領域は解放しない．enable は false になる
    void    free (void);   ///< 3つのテクスチャの名前と，パラメータ文字列を解放する
    void    clear(void) { free(); init();}   ///< 解放して，既定値に戻す

    void    dup(MaterialParam m);   ///< m の独立した複製にする．既に持っている領域は解放しない

    bool    isSetTexture(void) { return texture.isSetTexture();}   ///< テクスチャの名前が設定されているか
    bool    isSetBumpMap(void) { return bumpmap.isSetTexture();}   ///< Bump マップの名前が設定されているか
    bool    isSetSpecMap(void) { return specmap.isSetTexture();}   ///< Specular マップの名前が設定されているか

    //bool    isSetTextureParams(void) { return (texture.isSetColor() || bumpmap.isSetColor() || specmap.isSetColor());}
    //bool    isSetParams (void) { return (isSetTransparent() || isSetGlow() || isSetShininess() || isSetBright());}

    bool    isSetGlow   (void) { return (glow!=0.0);}   ///< 発光が 0 以外か
    bool    isSetBright (void) { return (bright!=0.0);}   ///< 明るさが 0 以外か
    bool    isSetShininess  (void) { return (shininess!=0.0);}   ///< 輝きが 0 以外か
    bool    isSetTransparent(void) { return (texture.getColor(3)<0.99);}   ///< テクスチャの色の透過が 0.99 未満か

    bool    isTransparency(void) { return (texture.hasAlphaChannel() || isSetTransparent());}   ///< 透明になり得るか．アルファチャンネルを持つか，透過が設定されている

    void    setTextureName(const char* name) { texture.setName(name);}   ///< テクスチャの名前を設定する．name は複製する
    void    setBumpMapName(const char* name) { bumpmap.setName(name);}   ///< Bump マップの名前を設定する．name は複製する
    void    setSpecMapName(const char* name) { specmap.setName(name);}   ///< Specular マップの名前を設定する．name は複製する

    char*   getTextureName(void) { return texture.getName();}       ///< 禁 free
    char*   getBumpMapName(void) { return bumpmap.getName();}       ///< 禁 free
    char*   getSpecMapName(void) { return specmap.getName();}       ///< 禁 free
    char*   getName(void);                                          ///< 禁 free

    void    setFullName(const char* extname);
    void    setParamString(const char* param) { if(param!=NULL) copy_s2Buffer(param, &paramstr);}   ///< パラメータ文字列を設定する．param は複製する．NULL は無視する
    void    addParamString(const char* param) { if(param!=NULL) cat_s2Buffer (param, &paramstr);}   ///< パラメータ文字列の後ろに付け加える．NULL は無視する
    char*   getParamString(void) { return (char*)paramstr.buf;}     ///< 禁 free

    void    setKind(char c) { kind = c;}   ///< オブジェクトの種類．'O'，'T'，'G'，'E'
//    void    setTransparent(double a) { if(a>1.0) a = 1.0; else if(a<0.0) a = 0.0; transparent = a;}
    void    setShininess(double s)   { /*if(s>1.0) s = 1.0; else if(s<0.0) s = 0.0;*/ shininess = s;}   ///< 輝きを設定する．範囲は検査しない
    void    setGlow(double g)        { /*if(g>1.0) g = 1.0; else if(g<0.0) g = 0.0;*/ glow = g;}   ///< 発光を設定する．範囲は検査しない
    void    setBright(double b)      { /*if(b>1.0) b = 1.0; else if(b<0.0) b = 0.0;*/ bright = b;}   ///< 明るさを設定する．範囲は検査しない
    void    setGlossiness (double g) { /*if(g>1.0) g = 1.0; else if(g<0.0) g = 0.0;*/ glossiness = g;}   ///< 滑らかさを設定する．範囲は検査しない
    void    setEnvironment(double e) { /*if(e>1.0) e = 1.0; else if(e<0.0) e = 0.0;*/ environment = e;}   ///< 環境光を設定する．範囲は検査しない
    void    setSpecExp(double s)     { /*if(s>1.0) l = 1.0; else if(s<0.0) l = 0.0;*/ speclightexp = s;}   ///< SpecularLightExponents を設定する．範囲は検査しない
    void    setLight(double l)       { /*if(l>1.0) l = 1.0; else if(l<0.0) l = 0.0;*/ light = l;}   ///< 周りを照らすライトを設定する．範囲は検査しない
    void    setAvatar(bool a)        { avatar = a;}   ///< メッシュアバターの材質かを設定する

    char    getKind(void)        { return kind;}   ///< オブジェクトの種類
    //double  getTransparent(void);
    double  getShininess(void)   { return shininess;}   ///< 輝き
    double  getGlow(void)        { return glow;}   ///< 発光
    double  getBright(void)      { return bright;}   ///< 明るさ
    double  getGlossiness (void) { return glossiness;}   ///< 滑らかさ
    double  getEnvironment(void) { return environment;}   ///< 環境光
    double  getSpecExp(void    ) { return speclightexp;}   ///< SpecularLightExponents
    double  getLight(void)       { return light;}   ///< 周りを照らすライト
    bool    isAvatar(void)       { return avatar;}   ///< メッシュアバターの材質か

    void    printParam(FILE* fp);   ///< 内容を fp に出力する（デバッグ用）．enable が false なら，その旨だけを出力する
    char*   getBase64Params(unsigned char cc='-');
};


/// p の独立した複製を new して返す．使い終わったら，free() を呼んでから delete する．
inline MaterialParam*  newMaterialParam(MaterialParam p) { MaterialParam* m = new MaterialParam(); m->dup(p); return m;}

bool   isSameMaterial(MaterialParam a, MaterialParam b);        ///< compare each texture names and colors


}       // namespace

#endif

