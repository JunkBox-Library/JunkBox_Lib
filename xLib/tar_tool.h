#ifndef  __JBXL_TAR_TOOL_H_
#define  __JBXL_TAR_TOOL_H_

/**
@brief   TAR ツール ヘッダ（生の tar データの検証と展開．zlib は不要）
@file    tar_tool.h
@author  Fumi.Iseki (C)
@date    2026/12/30

gzip の解凍は gz_tool の gz_decode_data() 等で行い，解凍した tar データをこのモジュールに渡す．

対応範囲
<ul>
<li>512Byte ブロック，8進数の数値フィールド，チェックサム（符号なし／符号付き），データ長とパディング，終端ブロック．</li>
<li>通常ファイル（typeflag '\0', '0', '7'），ディレクトリ（'5'．古い形式の '/' で終わる名前を含む）．</li>
<li>ustar の prefix，GNU の長い名前（'L'），POSIX pax 拡張ヘッダ（'x'）の path．</li>
<li>GNU の長いリンク先名（'K'）は読み飛ばす．pax のグローバルヘッダ（'g'）は無視する．</li>
<li>リンク，デバイス，FIFO 等（'1'〜'4', '6' 等）のエントリは作成せずに飛ばす（tar_count_files() の数には含む）．</li>
<li>未対応でデータの位置，論理的な大きさ，名前を正しく決められないものは，壊れたデータとしてエラーにする
  （tar_count_files() と tar_extract_data() の最初の全体の検証で検出し，何も書き込まない）．
  <ul>
  <li>GNU の base-256 の数値，GNU の sparse（'S'），pax の size がヘッダと異なる場合．</li>
  <li>pax の sparse（GNU.sparse.*．GNU tar の sparse 形式 0.0，0.1，1.0），マルチボリューム（GNU.volume.*），その他の GNU.*
    （GNU.dumpdir を除く），star の SCHILY.realsize，SCHILY.offset，SCHILY.filetype．</li>
  <li>pax のグローバルヘッダ（'g'）の path，size，linkpath（以降の全てのエントリの名前・位置を変える）．</li>
  </ul>
</li>
<li>pax のそれ以外のキーワード（mtime，atime，ctime，uid，gid，uname，gname，comment，charset，hdrcharset，linkpath，
  SCHILY.xattr.*，LIBARCHIVE.* 等）は，展開の結果に影響しないので無視する（所有者，時刻，拡張属性は復元しない）．</li>
<li>データの大きさは Buffer の int の範囲（2GB 未満）．全体をメモリ上で扱う．</li>
</ul>
*/

#include "xtools.h"


#define  TAR_BLOCK_SIZE     512


/////////////////////////////////////////////////////
// tar header
struct  _header_ustar {
    char name[100];
    char mode[8];
    char uid[8];
    char gid[8];
    char size[12];
    char mtime[12];
    char checksum[8];
    char typeflag[1];
    char linkname[100];
    char magic[6];
    char version[2];
    char uname[32];
    char gname[32];
    char devmajor[8];
    char devminor[8];
    char prefix[155];
    char pad[12];
};

typedef  struct _header_ustar  Tar_Header;


// エントリの種別（TarEntryCallback の type）
#define  TAR_ENTRY_TYPE_FILE    0       ///< 通常ファイル
#define  TAR_ENTRY_TYPE_DIR     1       ///< ディレクトリ


/**
展開のオプション．tar_init_extract_option() で初期化してから必要な項目を設定する．

コールバックは全て省略可（NULL）．ctx は全てのコールバックにそのまま渡される．

<ul>
<li>filter_name(name, ctx)
    エントリ名（tar に記録された名前の複製．'\0' で終端し，途中に '\0' を含まない）を変換する．name の内容は書き換えて
    よい（free_Buffer() して別の Buffer に置き換えることも可）．name の所有権は tar_extract_data() にあり，呼出しの後で
    解放される．戻り値が負数の場合は展開を中止し，その値を tar_extract_data() が返す（JBXL_MALLOC_ERROR など）．
    返す name は buf!=NULL，0<=vldsz<=bufsz，buf[vldsz]=='\0' で，途中に '\0' を含まないこと（違反は JBXL_ARGS_ERROR で中止）．
    元の名前と変換後の名前の両方に対して，危険な名前の検査を行う（変換で危険な名前を作った場合も飛ばす）．
    異なる元の名前を同じ名前に変換した場合は衝突（後のエントリは失敗）となる．</li>
<li>on_entry(rel, type, size, ctx)
    ファイルの書き込み・クローズ・確定，またはディレクトリの作成が成功した後に呼ばれる．
    rel は展開先からの相対パス（'/' 区切り）で，呼出しの間だけ有効．size はファイルの大きさ（ディレクトリは 0）．
    展開先自身を表すディレクトリ（"./" 等）では呼ばれない．</li>
<li>on_step(ctx)
    tar_count_files() が数えるエントリ 1つの処理（成功，スキップ，失敗のいずれでも）の後に呼ばれる．
    0以外を返すと展開を中止し，tar_extract_data() は JBXL_CANCEL を返す．</li>
</ul>
*/
typedef struct _tar_extract_option {
    mode_t  dir_mode;               ///< 作成するディレクトリのモード（umask が適用される）
    mode_t  file_mode;              ///< 作成するファイルのモード（umask が適用される．既定は dir_mode & 0666）
    int     overwrite;              ///< TRUE: 既存の通常ファイルを置き換える（一時ファイルに書いてから rename）．FALSE: 既存ファイルはエラー
    int     make_root;              ///< TRUE: 展開先のディレクトリが無ければ作成する（mkdirp()）．FALSE: 無ければエラー
    int     root_nofollow;          ///< TRUE: 展開先自身がシンボリックリンク（Windows ではリパースポイント）の場合はエラー

    int   (*filter_name)(Buffer* name, void* ctx);
    void  (*on_entry)(const char* rel, int type, size_t size, void* ctx);
    int   (*on_step)(void* ctx);
    void*   ctx;

    // 結果（tar_extract_data() が設定する）
    int     extracted;              ///< 作成したファイルとディレクトリの数
    int     skipped;                ///< 飛ばしたエントリの数（未対応の種別，展開先の外を指す名前，リンクを経由する名前など）
    int     failed;                 ///< 作成・書き込みに失敗したエントリ（名前の衝突を含む）の数
} TarExtractOption;


void    tar_init_extract_option(TarExtractOption* opt, mode_t dir_mode);   ///< 展開のオプションを初期化する
int     tar_count_files(Buffer tardata);                                    ///< tar データ全体を検証し，エントリの数を返す
int     tar_extract_data(Buffer tardata, const char* dir, TarExtractOption* opt);   ///< tar データを dir の下に展開する

// 互換用
void    extract_tTar(Buffer tardata, Buffer prefix, mode_t mode);         ///< tar データを prefix の下に展開する（既存ファイルは上書きしない）
void    extract_tTar_file(const char* fn);                                  ///< 未実装（何もしない）


#endif
