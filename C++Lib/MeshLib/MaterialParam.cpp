/**
@brief    テクスチャとマテリアルのパラメータのクラス TextureParam，MaterialParam の実装
@file     MaterialParam.cpp

複製，UV 座標の移動・拡大縮小・回転，同一性の判定，パラメータの Base64 文字列への変換を行う．
*/

#include "MaterialParam.h"


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////
// TextureParam クラス
//

void  TextureParam::init(void)
{
    name = init_Buffer();

    for (int i=0; i<4; i++) color[i] = 1.0;

    alphaChannel = false;
    alphaCutoff  = 0.0;
    alphaMode    = MATERIAL_ALPHA_BLENDING; //MATERIAL_ALPHA_NONE;

    shiftU       = 0.0;
    shiftV       = 0.0;
    scaleU       = 1.0;
    scaleV       = 1.0;
    rotate       = 0.0;

    flipU        = false;
    flipV        = false;

    return;
}


void  TextureParam::free (void)
{
    free_Buffer(&name);
    return;
}


void  TextureParam::dup(TextureParam t)
{
    *this = t;
    name = dup_Buffer(t.name);
}


void  TextureParam::execShift(UVMap<double>* uv, int num)
{
    for (int i=0; i<num; i++) {
        uv[i].u += shiftU;
        uv[i].v += shiftV;
    }
}


void  TextureParam::execInvShift(UVMap<double>* uv, int num)
{
    for (int i=0; i<num; i++) {
        uv[i].u -= shiftU;
        uv[i].v -= shiftV;
    }
}


void  TextureParam::execScale(UVMap<double>* uv, int num)
{
    double uu, vv;

    for (int i=0; i<num; i++) {
        uu = (uv[i].u - 0.5)*scaleU;
        vv = (uv[i].v - 0.5)*scaleV;
        uv[i].u = uu + 0.5;
        uv[i].v = vv + 0.5;
    }
}


void  TextureParam::execInvScale(UVMap<double>* uv, int num)
{
    if (scaleU<=0.0 || scaleV<=0.0) return;
    double uu, vv;

    for (int i=0; i<num; i++) {
        uu = (uv[i].u - 0.5)/scaleU;
        vv = (uv[i].v - 0.5)/scaleV;
        uv[i].u = uu + 0.5;
        uv[i].v = vv + 0.5;
    }
}


void  TextureParam::execRotate(UVMap<double>* uv, int num)
{
    double uu, vv;
    double cs = cos(rotate);
    double sn = sin(rotate);

    for (int i=0; i<num; i++) {
        uu = uv[i].u - 0.5;
        vv = uv[i].v - 0.5;
        uv[i].u =  uu*cs + vv*sn + 0.5;
        uv[i].v = -uu*sn + vv*cs + 0.5;
    }
}


void  TextureParam::execInvRotate(UVMap<double>* uv, int num)
{
    double uu, vv;
    double cs =  cos(rotate);
    double sn = -sin(rotate);

    for (int i=0; i<num; i++) {
        uu = uv[i].u - 0.5;
        vv = uv[i].v - 0.5;
        uv[i].u =  uu*cs + vv*sn + 0.5;
        uv[i].v = -uu*sn + vv*cs + 0.5;
    }
}


void  TextureParam::execTrans(UVMap<double>* uv, int num)
{
    DEBUG_MODE PRINT_MESG("JBXL::TextureParam::execTrans: shift = (%f %f), scale = (%f %f), rot = %f\n", shiftU, shiftV, scaleU, scaleV, rotate);
    if (flipU) { execFlipU(uv, num); flipU = false;}
    if (flipV) { execFlipV(uv, num); flipV = false;}
    if (isSetRotate()) execRotate(uv, num);
    if (isSetScale())  execScale (uv, num);
    if (isSetShift())  execShift (uv, num);

    return;
}


void  TextureParam::execInvTrans(UVMap<double>* uv, int num)
{
    if (flipU) { execFlipU(uv, num); flipU = false;}
    if (flipV) { execFlipV(uv, num); flipV = false;}
    if (isSetShift())  execInvShift (uv, num);
    if (isSetScale())  execInvScale (uv, num);
    if (isSetRotate()) execInvRotate(uv, num);

    return;
}


void  TextureParam::printParam(FILE* fp)
{
    fprintf(fp, "TextureParam.name         = %s\n", name.buf);
    fprintf(fp, "TextureParam.color        = (%f,%f,%f,%f) [RGBA]\n", color[0], color[1], color[2], color[3]);
    fprintf(fp, "TextureParam.shiftU       = %f\n", shiftU);
    fprintf(fp, "TextureParam.shiftV       = %f\n", shiftV);
    fprintf(fp, "TextureParam.scaleU       = %f\n", scaleU);
    fprintf(fp, "TextureParam.scaleV       = %f\n", scaleV);
    fprintf(fp, "TextureParam.rotate       = %f\n", rotate);
    
    if (flipU) fprintf(fp, "TextureParam.flipU        = true\n");
    else       fprintf(fp, "TextureParam.flipU        = false\n");
    if (flipV) fprintf(fp, "TextureParam.flipV        = true\n");
    else       fprintf(fp, "TextureParam.flipV        = false\n");

    if (alphaChannel) fprintf(fp, "TextureParam.alphaChannel = true\n");
    else              fprintf(fp, "TextureParam.alphaChannel = flase\n");

    fprintf(fp, "TextureParam.alphaMode    = %d (%d)\n", alphaMode, getAlphaMode());
    fprintf(fp, "TextureParam.alphaCutoff  = %f\n", alphaCutoff);

    fflush(fp);
    return;
}



////////////////////////////////////////////////////////////////////////////////

/**
@brief テクスチャ名，カラーを比べる

@param  a  比較するテクスチャのパラメータ
@param  b  比較するテクスチャのパラメータ
@retval true   同じ
@retval false  異なる
*/
bool  jbxl::isSameTexture(TextureParam a, TextureParam b)
{
    char* a_name = a.getName();
    char* b_name = b.getName();
    if (a_name!=NULL && b_name!=NULL) {
        if (strcmp(a_name, b_name)) return false;
    }
    else if (a_name!=NULL || b_name!=NULL) return false;

    //
    for (int i=0; i<4; i++) {
        if (a.getColor(i)!=b.getColor(i)) return false;
    }

    return true;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// MaterialParam クラス
//

void  MaterialParam::init(void)
{
    enable = false;

    texture.init();
    bumpmap.init();
    specmap.init();

    paramstr = init_Buffer();

//    transparent = 1.0;
    kind        = 'O';  // OBJECT
    shininess   = 0.0;
    glow        = 0.0;
    bright      = 0.0;
    glossiness  = 0.0;  ///< 光沢
    speclightexp= 0.0;  ///< SpecularLightExponents (Glossiness)
    environment = 0.0;  ///< 環境光
    light       = 0.0;
    avatar      = false;

    mapping     = 0;
    mflags      = 0;
    others      = 0;

    return;
}


void  MaterialParam::free (void)
{
    texture.free();
    bumpmap.free();
    specmap.free();

    free_Buffer(&paramstr);

    return;
}


void  MaterialParam::dup(MaterialParam m)
{
    *this = m;
    
    texture.dup(m.texture);
    bumpmap.dup(m.bumpmap);
    specmap.dup(m.specmap);

    paramstr = make_Buffer_str(m.getParamString());
}


char* MaterialParam::getName(void)
{
    if (texture.isSetTexture()) {
        return texture.getName();
    }
    if (bumpmap.isSetTexture()) {
        return bumpmap.getName();
    }
    if (specmap.isSetTexture()) {
        return specmap.getName();
    }
    return NULL;
}


/**
@param ext 拡張子
*/
void  MaterialParam::setFullName(const char* ext)
{
    if (ext==NULL) return;

    if (texture.isSetTexture()) {
        if (ext[0]!='.') texture.addName(".");
        texture.addName(ext);
    }
    if (bumpmap.isSetTexture()) {
        if (ext[0]!='.') bumpmap.addName(".");
        bumpmap.addName(ext);
    }
    if (specmap.isSetTexture()) {
        if (ext[0]!='.') specmap.addName(".");
        specmap.addName(ext);
    }
}


/*
double MaterialParam::getTransparent(void)
{
    int    almode = texture.getAlphaMode();
    double cutoff = texture.getAlphaCutoff();
    double transp = transparent;
    double alpha  = texture.getColor(3);
    if (alpha<0.99) {
        almode = MATERIAL_ALPHA_BLENDING;   // Blending Mode
        cutoff = 0.0;
        transp = alpha;
        texture.setAlphaMode(almode);
        texture.setAlphaCutoff(cutoff);
    }
    if (cutoff==0.0 && almode!=MATERIAL_ALPHA_BLENDING) transp = 1.0;    // cutoff==0.0 のときは Blending Modeとするため
    transparent = transp;
    return transp;
}
*/


void  MaterialParam::printParam(FILE* fp)
{
    if (!enable) {
        fprintf(fp, "MaterialParam::printParam: MaterialParam is disable\n");
        return;
    }

    fprintf(fp, "----------------------------------------------\n");

    fprintf(fp, "Texture\n");
    texture.printParam(fp);
    fprintf(fp, "\n");
    if (specmap.isSetTexture()) {
        fprintf(fp, "SpecMap\n");
        specmap.printParam(fp);
        fprintf(fp, "\n");
    }
    if (bumpmap.isSetTexture()) {
        fprintf(fp, "BumpMap\n");
        bumpmap.printParam(fp);
        fprintf(fp, "\n");
    }

    fprintf(fp, "----------------------------------------------\n");
    fprintf(fp, "MaterialParam.paramstr    = %s\n", paramstr.buf);
//    fprintf(fp, "MaterialParam.transparent = %f\n", transparent);
    fprintf(fp, "MaterialParam.shininess   = %f\n", shininess);
    fprintf(fp, "MaterialParam.glow        = %f\n", glow);
    fprintf(fp, "MaterialParam.bright      = %f\n", bright);
    fprintf(fp, "MaterialParam.mapping     = %d\n", mapping);
    fprintf(fp, "MaterialParam.mflags      = %d\n", mflags);
    fprintf(fp, "MaterialParam.others      = %d\n", others);
    
    fprintf(fp, "MaterialParam.glossiness  = %f\n", glossiness);
    fprintf(fp, "MaterialParam.environment = %f\n", environment);
    fprintf(fp, "MaterialParam.avatar      = %d\n", avatar ? 1 : 0);

    fflush(fp);
    return;
}


/**
マテリアルの各パラメータを Base64で文字列化する．ただし '/' はファイル名として使用できないので，cc に変換される．@n
戻りポインタは free する必要がある．

@param cc Base64 文字列中の / を置き換える文字
@return マテリアルの各パラメータをBase64で文字列化したデータへのポインタ．33バイト（32文字と終端の NUL）．失敗時は NULL．
*/
char*  MaterialParam::getBase64Params(unsigned char cc)
{
    //printParam(stderr);

    uByte attr[MATERIAL_ATTR_LEN];

    double red     = texture.getColor(0);
    double green   = texture.getColor(1);
    double blue    = texture.getColor(2);
    double transp  = texture.getColor(3);
    //double transp  = getTransparent();
    double cutoff  = texture.getAlphaCutoff();
    int  alphaMode = texture.getAlphaMode();
    bool hasAlpha  = texture.hasAlphaChannel();
    /*
    short int rotate = (short int)((int)(texture.getRotate()*2000.)%32768);     // 2Byte化
    short int shiftu = (short int)((int)(texture.getShiftU()*2000.)%32768);
    short int shiftv = (short int)((int)(texture.getShiftV()*2000.)%32768);
    short int scaleu = (short int)((int)(texture.getScaleU()*100. )%32768);
    short int scalev = (short int)((int)(texture.getScaleV()*100. )%32768);
    */
    int alphamode = 0;
    if (hasAlpha) alphamode = alphaMode*10 + 1;
    else          alphamode = alphaMode*10;

    memset(attr, 0, MATERIAL_ATTR_LEN);
    attr[MATERIAL_ATTR_COLOR_RED]   = (uByte)((1.0 - red   )*255);
    attr[MATERIAL_ATTR_COLOR_GREEN] = (uByte)((1.0 - green )*255);
    attr[MATERIAL_ATTR_COLOR_BLUE]  = (uByte)((1.0 - blue  )*255);
    attr[MATERIAL_ATTR_TRANSPARENT] = (uByte)((1.0 - transp)*255);
    attr[MATERIAL_ATTR_ALPHACUTOFF] = (uByte)(cutoff*255);
    attr[MATERIAL_ATTR_SHININESS]   = (uByte)(shininess*255);
    attr[MATERIAL_ATTR_GLOW]        = (uByte)(glow*255);
    attr[MATERIAL_ATTR_BRIGHT]      = (uByte)(bright*255);
    attr[MATERIAL_ATTR_LIGHT]       = (uByte)(light*255);
    attr[MATERIAL_ATTR_ALPHAMODE]   = (uByte)(alphamode);
    double specexp = speclightexp;
    double envint  = environment;
    if (specexp<0.0) specexp = 0.0; else if (specexp>1.0) specexp = 1.0;
    if (envint <0.0) envint  = 0.0; else if (envint >1.0) envint  = 1.0;
    attr[MATERIAL_ATTR_SPECEXP]     = (uByte)(specexp*255);
    attr[MATERIAL_ATTR_ENVIRONMENT] = (uByte)(envint*255);
    attr[MATERIAL_ATTR_AVATAR]      = avatar ? 1 : 0;
    /*
    memcpy(attr + MATERIAL_ATTR_SHIFT_U, &shiftu, 2);
    memcpy(attr + MATERIAL_ATTR_SHIFT_V, &shiftv, 2);
    memcpy(attr + MATERIAL_ATTR_SCALE_U, &scaleu, 2);
    memcpy(attr + MATERIAL_ATTR_SCALE_V, &scalev, 2);
    memcpy(attr + MATERIAL_ATTR_ROTATE,  &rotate, 2);
    */
    attr[MATERIAL_ATTR_OBJECT]      = kind;

    char* params = (char*)encode_base64_filename(attr, MATERIAL_ATTR_LEN, cc);  // 要 free   / -> cc

    return params;
}



////////////////////////////////////////////////////////////////////////////////

/**
@brief マテリアルのパラメータを比べる．

@param  a  比較するマテリアルのパラメータ
@param  b  比較するマテリアルのパラメータ
@retval true   同じ
@retval false  異なる
*/
bool  jbxl::isSameMaterial(MaterialParam a, MaterialParam b)
{
    if (!isSameTexture(a.texture, b.texture)) return false;
    if (!isSameTexture(a.bumpmap, b.bumpmap)) return false;
    if (!isSameTexture(a.specmap, b.specmap)) return false;

    //
    bool ret = true;

    char* a_param = a.getBase64Params();
    char* b_param = b.getBase64Params();
    //
    if (a_param!=NULL && b_param!=NULL) {
        if (strcmp(a_param, b_param)) ret = false;
    }
    else if (a_param!=NULL || b_param!=NULL) {
        ret = false;
    }
    if (a_param!=NULL) ::free(a_param);
    if (b_param!=NULL) ::free(b_param);

    return ret;
}

