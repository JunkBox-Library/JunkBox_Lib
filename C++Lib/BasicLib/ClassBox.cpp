/**
@brief    ClassBox.h の仮想クラスを通して使用する，アプリケーション共通のグローバルポインタの実体
@file     ClassBox.cpp
@author   Fumi.Iseki (C)

処理中のフレーム，表示，テキスト出力，進行状況カウンタの各ポインタを定義する．
*/

#include "ClassBox.h"


using namespace jbxl;


////////////////////////////////////////////////////////////////////
// グローバルインターフェイス
CVFrame*        jbxl::GLFrame = NULL;
CVDisplay*      jbxl::GLDisplay = NULL;
CVTextDocument* jbxl::GLTextDocument = NULL;


////////////////////////////////////////////////////////////////////
// グローバルカウンタ
CVCounter*  jbxl::GLCounter = NULL;





