/**
@brief   TAR ツール（生の tar データの検証と展開．zlib は不要）
@file
@author  Fumi.Iseki (C)
@date    2026/12/30

tar_count_files() と tar_extract_data() は同じ走査関数（tar_scan_next()）で検証する．
tar_extract_data() は展開の前に tar_count_files() で全体を検証するので，構造が壊れた tar では何も書き込まない．

展開の安全性
<ul>
<li>tar 内の名前は信用しない．元の名前（tar に記録された名前）と，変換（filter_name）・正規化の後の名前の両方を検査する．
  <ul>
  <li>元の名前: 長さが TAR_NAME_MAX を超えるもの，'/' と '\' のどちらで区切っても ".." などドットだけからなる 2文字以上の
    要素を含むもの，先頭がドライブ指定（"C:" 等）のもの，先頭の 2文字が '\' を含む区切り（UNC，<code>\\\\?\\</code> 等）のものは飛ばす
    （全てのプラットフォームで同じ規則）．</li>
  <li>互換のために許す変換: 先頭の '/'（GNU tar と同じ），空の要素，"." の要素は除く．filter_name による文字の置き換え</li>
  <li>変換後の名前: '/' で区切った要素のうち空の要素と "." は除き，".." などドットだけからなる 2文字以上の要素を含む名前は
    飛ばす．</li>
  </ul>
</li>
<li>POSIX では展開先のディレクトリを開き，そのファイル記述子を基準に mkdirat()/openat()/renameat() を使う．
  中間のディレクトリは O_NOFOLLOW|O_DIRECTORY で開くので，既存のシンボリックリンクを辿らない．
  既存のシンボリックリンクを経由する名前は飛ばし，既存の種別が合わない（ディレクトリの位置にファイルがある，
  ファイルの位置に FIFO やデバイスがある等）場合はエラーとする．</li>
<li>Windows では '\' も区切りとし，予約デバイス名（CON, NUL, COM1 等）の要素には先頭に '_' を付ける．
  ':' を含む要素（ドライブ指定，代替データストリーム）と，末尾がドットか空白の要素は飛ばす．
  既存のリパースポイント（シンボリックリンク，ジャンクション等）を経由する名前は飛ばし，GetFullPathName() の
  後のパスが展開先の内部であることを確認する．ただし，検査と作成の間に他のプロセスが展開先を書き換える場合
  （非協調的な競合）は防げない．</li>
<li>リンク，デバイス等のエントリは作成しない．アーカイブ内の所有者，許可属性，時刻は復元しない．</li>
<li>新規のファイルは排他的に作成する（O_EXCL / CREATE_NEW）．書き込みに失敗した場合は，作成したファイルを削除する．</li>
<li>既存の通常ファイルは overwrite が TRUE の場合だけ置き換える．同じディレクトリに一時ファイルを排他的に作成して
  書き込み，成功した後に rename する．既存のファイルを直接切り詰めないので，ハードリンクの他の名前の内容は変わらない．</li>
<li>1つの tar の中で，異なる元の名前が変換・正規化の後に同じ名前になる場合（Windows では大文字・小文字の違いや予約名の
  変換によるものを含む）は衝突として，後のエントリを書き込まずに失敗とする（overwrite が TRUE でも先のエントリを消さない）．
  元の名前の表記揺れ（"./a"，"a"，"a//b" 等）は同じ名前として扱う．同じ名前のファイルの再登場は，overwrite が FALSE なら
  失敗，TRUE なら後のエントリで置き換える（従来どおり）．ディレクトリどうしの衝突は統合する（内容が無く，中のファイルは
  それぞれ検査されるため）．ファイルとディレクトリの衝突は失敗とする．</li>
<li>展開先自身（dir）は，最初の書き込みの前に既存のディレクトリであることを確認する（Windows を含む）．</li>
<li>失敗した場合も，それまでに展開したファイルとディレクトリは削除しない．</li>
</ul>
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif

#include <limits.h>
#include <stdint.h>
#include <errno.h>
#include <ctype.h>
#include <string.h>
#include <sys/stat.h>

#ifndef WIN32
  #include <fcntl.h>
  #include <unistd.h>
#endif

#include "tar_tool.h"
#include "jbxl_state.h"


#define  TAR_SCAN_ENTRY     1       ///< エントリを読んだ
#define  TAR_SCAN_END       0       ///< 終端ブロックに達した

#define  TAR_TYPE_FILE      0       ///< 通常ファイル
#define  TAR_TYPE_DIR       1       ///< ディレクトリ
#define  TAR_TYPE_LONGNAME  2       ///< GNU Long Link（長いファイル名）
#define  TAR_TYPE_LONGLINK  3       ///< GNU Long Link（長いリンク先名）
#define  TAR_TYPE_PAX       4       ///< POSIX pax 拡張ヘッダ
#define  TAR_TYPE_PAXG      5       ///< POSIX pax グローバル拡張ヘッダ（展開に影響しないキーワードだけなら無視する）
#define  TAR_TYPE_SPARSE    6       ///< GNU sparse（未対応．データの位置を決められないのでエラー）
#define  TAR_TYPE_OTHER     7       ///< リンク，デバイスなど（作成しない）

#define  TAR_TEMP_RETRY     16      ///< 一時ファイル名の生成の試行回数
#define  TAR_NAME_MAX       4096    ///< エントリ名（元の名前）の長さの上限


/// tar_scan_next() が返すエントリの情報（ポインタは tar データの内部を指す）
typedef struct {
    Tar_Header  header;
    int         type;               ///< TAR_TYPE_FILE, TAR_TYPE_DIR, TAR_TYPE_OTHER
    size_t      data;               ///< ペイロードの位置
    size_t      len;                ///< ペイロードの長さ
    const char* lname;              ///< pax の path または GNU の長い名前（無ければ NULL）．'\0' で終端していない
    size_t      lname_len;
} TarScanEntry;


// 走査の状態
typedef struct {
    const unsigned char* buf;
    size_t      total;
    size_t      pos;
} TarScanState;



////////////////////////////////////////////////////////////////////////////////////////////////
// 構造の検証
//

/**
static int  tar_parse_octal(const char* field, size_t length, unsigned long long* value)

tar の数値フィールド（8進数）を読む．
先頭の空白を許し，数字の後は NUL または空白だけを許す．
数字が無い，不正な文字を含む，GNU の base-256 表現（未対応）の場合は FALSE を返す．
*/
static int  tar_parse_octal(const char* field, size_t length, unsigned long long* value)
{
    if (field==NULL || length==0 || value==NULL) return FALSE;
    if (((unsigned char)field[0]) & 0x80) return FALSE;         // base-256 表現は未対応

    size_t i = 0;
    while (i<length && field[i]==' ') i++;
    size_t start = i;
    unsigned long long result = 0;
    while (i<length && field[i]>='0' && field[i]<='7') {
        if (result>(ULLONG_MAX>>3)) return FALSE;
        result = (result<<3) + (unsigned long long)(field[i]-'0');
        i++;
    }
    if (i==start) return FALSE;
    while (i<length && (field[i]==' ' || field[i]=='\0')) i++;
    if (i!=length) return FALSE;

    *value = result;
    return TRUE;
}


static int  tar_is_zero_block(const unsigned char* block, size_t length)
{
    size_t i;
    for (i=0; i<length; i++) {
        if (block[i]!='\0') return FALSE;
    }
    return TRUE;
}


/**
static int  tar_check_sum(const unsigned char* block)

ヘッダのチェックサムを検査する．符号なし（POSIX）と符号付き（古い実装）の和のどちらかに一致すればよい．
*/
static int  tar_check_sum(const unsigned char* block)
{
    Tar_Header  header;
    memcpy(&header, block, sizeof(Tar_Header));

    unsigned long long chksum = 0;
    if (!tar_parse_octal(header.checksum, sizeof(header.checksum), &chksum)) return FALSE;

    size_t offset = (size_t)(header.checksum - (char*)&header);
    unsigned long long usum = 0;
    long long ssum = 0;
    size_t i;
    for (i=0; i<TAR_BLOCK_SIZE; i++) {
        unsigned char cc = block[i];
        if (i>=offset && i<offset+sizeof(header.checksum)) cc = ' ';
        usum += cc;
        ssum += (signed char)cc;
    }
    if (chksum==usum) return TRUE;
    if (ssum>=0 && chksum==(unsigned long long)ssum) return TRUE;
    return FALSE;
}


static int  tar_entry_type(const Tar_Header* header)
{
    switch (header->typeflag[0]) {
        case '\0':
        case '0':
        case '7': {     // 7 は contiguous file（通常ファイルとして扱う）
            // 古い形式では名前が '/' で終わるものはディレクトリ
            size_t nlen = strnlen(header->name, sizeof(header->name));
            if (nlen>0 && header->name[nlen-1]=='/') return TAR_TYPE_DIR;
            return TAR_TYPE_FILE;
        }
        case '5': return TAR_TYPE_DIR;
        case 'L': return TAR_TYPE_LONGNAME;
        case 'K': return TAR_TYPE_LONGLINK;
        case 'x': return TAR_TYPE_PAX;
        case 'g': return TAR_TYPE_PAXG;
        case 'S': return TAR_TYPE_SPARSE;
    }
    return TAR_TYPE_OTHER;
}


/**
static int  tar_next_block(TarScanState* st, Tar_Header* header, size_t* data, size_t* len)

pos の位置のヘッダブロックを 1つ読む（拡張ヘッダの解釈は tar_scan_next() で行う）．

@retval TAR_SCAN_ENTRY  ヘッダを読んだ．*pos は次のヘッダの位置．*data はペイロードの位置，*len はその長さ．
@retval TAR_SCAN_END    終端ブロック（全て 0 のブロック）に達した．
@retval 負数            壊れたデータ．
*/
static int  tar_next_block(TarScanState* st, Tar_Header* header, size_t* data, size_t* len)
{
    if (st->pos>st->total) return JBXL_ARGS_ERROR;

    size_t remain = st->total - st->pos;
    if (remain<TAR_BLOCK_SIZE) {
        // PRINT_MESG は if 文に展開される場合があるため，波括弧で囲む
        if (remain==0) {
            PRINT_MESG("tar_tool: ERROR: tar end-of-archive block is not found (truncated data?)\n");
        }
        else {
            PRINT_MESG("tar_tool: ERROR: incomplete tar block at the end of data (%zu bytes)\n", remain);
        }
        return JBXL_INCOMPLETE;
    }

    const unsigned char* block = st->buf + st->pos;
    if (tar_is_zero_block(block, TAR_BLOCK_SIZE)) {
        // 終端ブロック．以降は 0 のパディングのはず（GNU tar と同じく，以降のデータは無視する）
        if (!tar_is_zero_block(block + TAR_BLOCK_SIZE, remain - TAR_BLOCK_SIZE)) {
            PRINT_MESG("tar_tool: WARNING: data after the tar end-of-archive block is ignored\n");
        }
        st->pos = st->total;
        return TAR_SCAN_END;
    }

    if (!tar_check_sum(block)) {
        PRINT_MESG("tar_tool: ERROR: invalid tar header checksum at offset %zu\n", st->pos);
        return JBXL_ERROR;
    }
    memcpy(header, block, sizeof(Tar_Header));

    unsigned long long size = 0;
    if (!tar_parse_octal(header->size, sizeof(header->size), &size)) {
        PRINT_MESG("tar_tool: ERROR: invalid or unsupported size field in tar header at offset %zu\n", st->pos);
        return JBXL_ERROR;
    }

    remain -= TAR_BLOCK_SIZE;
    if (size>(unsigned long long)remain) {
        PRINT_MESG("tar_tool: ERROR: tar entry data exceeds the end of data (%llu > %zu)\n", size, remain);
        return JBXL_INCOMPLETE;
    }
    size_t dlen = (size_t)size;
    size_t padding = (TAR_BLOCK_SIZE - dlen%TAR_BLOCK_SIZE) % TAR_BLOCK_SIZE;
    if (padding>remain-dlen) {
        PRINT_MESG("tar_tool: ERROR: tar entry padding exceeds the end of data\n");
        return JBXL_INCOMPLETE;
    }

    *data = st->pos + TAR_BLOCK_SIZE;
    *len  = dlen;
    st->pos = *data + dlen + padding;
    return TAR_SCAN_ENTRY;
}


/// pax 拡張ヘッダの情報
typedef struct {
    const char* path;               ///< path の値（無ければ NULL）．'\0' で終端していない
    size_t      plen;
    unsigned long long size;        ///< size の値（has_size が TRUE の場合）
    int         has_size;
} TarPaxInfo;


/**
static int  tar_pax_key_prefix(const unsigned char* key, size_t klen, const char* prefix)

pax のキーワード key（長さ klen）が先頭 prefix（'.' で終わる）を持つか？

@retval TRUE  持つ
@retval FALSE 持たない
*/
static int  tar_pax_key_prefix(const unsigned char* key, size_t klen, const char* prefix)
{
    size_t n = strlen(prefix);
    return (klen>=n && !memcmp(key, prefix, n)) ? TRUE : FALSE;
}


static int  tar_pax_key_is(const unsigned char* key, size_t klen, const char* word)
{
    return (klen==strlen(word) && !memcmp(key, word, klen)) ? TRUE : FALSE;
}


/**
static void  tar_print_pax_key(const char* mesg, const unsigned char* key, size_t klen)

キーワードを（表示できない文字を '?' にして，最大 64文字）表示する．
*/
static void  tar_print_pax_key(const char* mesg, const unsigned char* key, size_t klen)
{
    char  str[68];
    size_t i, n = klen>64 ? 64 : klen;
    for (i=0; i<n; i++) str[i] = (key[i]>=0x20 && key[i]<0x7f) ? (char)key[i] : '?';
    str[n] = '\0';
    PRINT_MESG("tar_tool: ERROR: %s \"%s%s\"\n", mesg, str, klen>64 ? "..." : "");
    UNUSED(str);
    UNUSED(mesg);
}


/**
static int  tar_parse_pax(const unsigned char* data, size_t len, int global, TarPaxInfo* pax)

pax 拡張ヘッダのレコード（"長さ キー=値\n" の並び）を検査し，キーワードを分類する．
global が TRUE の場合はグローバル拡張ヘッダ（'g'．以降の全てのエントリに適用される）．

キーワードの扱い（データの位置，論理的な大きさ，名前の解釈を変えるものを無視すると，誤ったファイルを正常に
展開してしまうので，対応していないものはエラーにする）

<ul>
<li>採用する: path（'x' のみ．'\0' を含む場合はエラー），size（'x' のみ．ヘッダの size と同じ値の場合だけ受け付ける．
  tar_scan_next() で比較する）．値が空の path は「指定なし」．</li>
<li>エラー:   GNU.sparse.*（GNU tar の sparse 0.0/0.1/1.0．データの並びと論理的な大きさ，名前が変わる），
            GNU.volume.*（マルチボリューム．ファイルの一部だけを含む），その他の GNU.*（GNU.dumpdir を除く），
            SCHILY.realsize，SCHILY.offset，SCHILY.filetype（star の sparse，マルチボリューム，種別の変更），
            グローバルヘッダの path，size，linkpath（以降の全てのエントリの名前・位置を変える）．</li>
<li>無視する: 上記以外（mtime，atime，ctime，uid，gid，uname，gname，comment，charset，hdrcharset，linkpath，
            SCHILY.xattr.*，SCHILY.acl.*，LIBARCHIVE.*，GNU.dumpdir 等）．このモジュールは所有者・時刻・拡張属性を
            復元せず，名前は記録されたバイト列のまま扱い，リンクは作成しないので，これらは展開の結果に影響しない．</li>
</ul>

@retval TRUE 正常．
@retval FALSE 不正な形式または未対応のキーワード（理由を表示する）．
*/
static int  tar_parse_pax(const unsigned char* data, size_t len, int global, TarPaxInfo* pax)
{
    size_t pos = 0;
    while (pos<len) {
        // 長さ（10進数．レコード全体の長さ）
        size_t i = pos;
        unsigned long long rlen = 0;
        while (i<len && data[i]>='0' && data[i]<='9') {
            if (rlen>(ULLONG_MAX - 9)/10) return FALSE;
            rlen = rlen*10 + (unsigned long long)(data[i]-'0');
            i++;
        }
        if (i==pos || i>=len || data[i]!=' ') {
            PRINT_MESG("tar_tool: ERROR: invalid pax extended header record\n");
            return FALSE;
        }
        if (rlen>(unsigned long long)(len - pos) || rlen<=(unsigned long long)(i - pos + 1)) {
            PRINT_MESG("tar_tool: ERROR: invalid pax extended header record length\n");
            return FALSE;
        }
        size_t end = pos + (size_t)rlen;        // レコードの次の位置
        if (data[end-1]!='\n') {
            PRINT_MESG("tar_tool: ERROR: invalid pax extended header record end\n");
            return FALSE;
        }

        const unsigned char* key = data + i + 1;
        const unsigned char* rec_end = data + end - 1;      // '\n' の位置
        const unsigned char* eq = (const unsigned char*)memchr(key, '=', (size_t)(rec_end - key));
        if (eq==NULL || eq==key) {
            PRINT_MESG("tar_tool: ERROR: invalid pax extended header keyword\n");
            return FALSE;
        }
        size_t klen = (size_t)(eq - key);
        const unsigned char* val = eq + 1;
        size_t vlen = (size_t)(rec_end - val);

        if (tar_pax_key_prefix(key, klen, "GNU.sparse.")) {
            tar_print_pax_key("pax sparse file is not supported. keyword:", key, klen);
            return FALSE;
        }
        if (tar_pax_key_prefix(key, klen, "GNU.volume.")) {
            tar_print_pax_key("pax multi-volume entry is not supported. keyword:", key, klen);
            return FALSE;
        }
        if (tar_pax_key_prefix(key, klen, "GNU.") && !tar_pax_key_is(key, klen, "GNU.dumpdir")) {
            tar_print_pax_key("unsupported pax keyword:", key, klen);
            return FALSE;
        }
        if (tar_pax_key_is(key, klen, "SCHILY.realsize") || tar_pax_key_is(key, klen, "SCHILY.offset") ||
            tar_pax_key_is(key, klen, "SCHILY.filetype")) {
            tar_print_pax_key("unsupported pax keyword:", key, klen);
            return FALSE;
        }

        if (tar_pax_key_is(key, klen, "path")) {
            if (global) {
                tar_print_pax_key("unsupported keyword in pax global header:", key, klen);
                return FALSE;
            }
            if (memchr(val, '\0', vlen)!=NULL) {
                PRINT_MESG("tar_tool: ERROR: pax path contains NUL\n");
                return FALSE;
            }
            pax->path = (vlen>0) ? (const char*)val : NULL;
            pax->plen = vlen;
        }
        else if (tar_pax_key_is(key, klen, "size")) {
            if (global) {
                tar_print_pax_key("unsupported keyword in pax global header:", key, klen);
                return FALSE;
            }
            unsigned long long sz = 0;
            size_t k;
            if (vlen==0) {
                PRINT_MESG("tar_tool: ERROR: invalid pax size\n");
                return FALSE;
            }
            for (k=0; k<vlen; k++) {
                if (val[k]<'0' || val[k]>'9' || sz>(ULLONG_MAX - 9)/10) {
                    PRINT_MESG("tar_tool: ERROR: invalid pax size\n");
                    return FALSE;
                }
                sz = sz*10 + (unsigned long long)(val[k]-'0');
            }
            pax->size = sz;
            pax->has_size = TRUE;
        }
        else if (global && tar_pax_key_is(key, klen, "linkpath")) {
            tar_print_pax_key("unsupported keyword in pax global header:", key, klen);
            return FALSE;
        }
        pos = end;
    }
    return TRUE;
}


/**
static int  tar_scan_next(TarScanState* st, TarScanEntry* ent)

次のエントリ（拡張ヘッダを除く）を読む．GNU の長い名前と pax の path は ent->lname に設定する．

@retval TAR_SCAN_ENTRY  エントリを読んだ．
@retval TAR_SCAN_END    終端ブロックに達した．
@retval 負数            壊れたデータ，または未対応で位置を決められないデータ．
*/
static int  tar_scan_next(TarScanState* st, TarScanEntry* ent)
{
    const char* long_name = NULL;       // GNU の長い名前
    size_t long_len = 0;
    TarPaxInfo pax;                     // pax の path, size
    int  has_pax  = FALSE;
    memset(&pax, 0, sizeof(pax));
    int  pending  = FALSE;              // 拡張ヘッダの後にエントリが続くはず

    while (TRUE) {
        size_t data = 0, len = 0;
        int ret = tar_next_block(st, &ent->header, &data, &len);
        if (ret<0) return ret;
        if (ret==TAR_SCAN_END) {
            if (pending) {
                PRINT_MESG("tar_tool: ERROR: extended header is not followed by an entry\n");
                return JBXL_INCOMPLETE;
            }
            return TAR_SCAN_END;
        }

        int type = tar_entry_type(&ent->header);
        if (type==TAR_TYPE_LONGNAME || type==TAR_TYPE_LONGLINK) {
            // 名前は '\0' で終端していない場合がある
            size_t nlen = strnlen((const char*)&st->buf[data], len);
            if (nlen==0) {
                PRINT_MESG("tar_tool: ERROR: empty GNU Long Link header\n");
                return JBXL_ERROR;
            }
            if (type==TAR_TYPE_LONGNAME) {
                long_name = (const char*)&st->buf[data];
                long_len  = nlen;
            }
            pending = TRUE;
            continue;
        }
        if (type==TAR_TYPE_PAX) {
            if (has_pax) {
                PRINT_MESG("tar_tool: ERROR: duplicated pax extended header\n");
                return JBXL_ERROR;
            }
            if (!tar_parse_pax(&st->buf[data], len, FALSE, &pax)) {
                PRINT_MESG("tar_tool: ERROR: invalid or unsupported pax extended header at offset %zu\n", data - TAR_BLOCK_SIZE);
                return JBXL_ERROR;
            }
            has_pax = TRUE;
            pending = TRUE;
            continue;
        }
        if (type==TAR_TYPE_PAXG) {
            // グローバル拡張ヘッダ．展開の結果に影響しないキーワードだけなら無視する（tar_parse_pax()）
            TarPaxInfo gpax;
            memset(&gpax, 0, sizeof(gpax));
            if (!tar_parse_pax(&st->buf[data], len, TRUE, &gpax)) {
                PRINT_MESG("tar_tool: ERROR: invalid or unsupported pax global header at offset %zu\n", data - TAR_BLOCK_SIZE);
                return JBXL_ERROR;
            }
            continue;
        }
        if (type==TAR_TYPE_SPARSE) {
            PRINT_MESG("tar_tool: ERROR: GNU sparse file is not supported\n");
            return JBXL_ERROR;
        }

        // pax の size（データの位置に影響する）はヘッダの size と一致しなければならない
        if (pax.has_size) {
            unsigned long long hsize = 0;
            tar_parse_octal(ent->header.size, sizeof(ent->header.size), &hsize);    // tar_next_block() で検査済み
            if (pax.size!=hsize) {
                PRINT_MESG("tar_tool: ERROR: pax size is not supported (%llu != %llu)\n", pax.size, hsize);
                return JBXL_ERROR;
            }
        }

        ent->type = type;
        ent->data = data;
        ent->len  = len;
        if (pax.path!=NULL) {
            ent->lname = pax.path;
            ent->lname_len = pax.plen;
        }
        else {
            ent->lname = long_name;
            ent->lname_len = long_len;
        }
        return TAR_SCAN_ENTRY;
    }
}


static int  tar_check_buffer(Buffer tardata)
{
    if (tardata.buf==NULL || tardata.vldsz<=0 || tardata.bufsz<tardata.vldsz) return JBXL_ARGS_ERROR;
    if (tardata.state<0) {
        PRINT_MESG("tar_tool: ERROR: tar data is incomplete (state = %d)\n", tardata.state);
        return JBXL_INCOMPLETE;
    }
    return JBXL_NORMAL;
}


/**
int  tar_count_files(Buffer tardata)

tar データ全体の構造を検証し，エントリ（GNU の長い名前，pax 拡張ヘッダを除く）の数を返す．
未対応の種別（リンク，デバイスなど）のエントリも数に含む．tar_extract_data() の on_step が呼ばれる回数と同じ．

@param  tardata  解凍した tar データ．tardata.state が負数（解凍エラー等）の場合は JBXL_INCOMPLETE．
@return 0以上: エントリの数．
@retval JBXL_ARGS_ERROR  不正な引数．
@retval JBXL_INCOMPLETE  データが途中で終わっている．
@retval JBXL_ERROR       壊れたデータ，または未対応で位置を決められないデータ．
*/
int  tar_count_files(Buffer tardata)
{
    int ret = tar_check_buffer(tardata);
    if (ret<0) return ret;

    TarScanState st;
    st.buf   = tardata.buf;
    st.total = (size_t)tardata.vldsz;
    st.pos   = 0;

    int num = 0;
    while (TRUE) {
        TarScanEntry ent;
        ret = tar_scan_next(&st, &ent);
        if (ret<0) return ret;
        if (ret==TAR_SCAN_END) break;
        if (num==INT_MAX) return JBXL_ERROR;
        num++;
    }
    return num;
}



////////////////////////////////////////////////////////////////////////////////////////////////
// 名前
//

#ifdef WIN32
/*
static int  tar_is_reserved_name(const char* name, size_t len)

Windows の予約デバイス名（CON, PRN, AUX, NUL, COM0-9, LPT0-9）か？ 拡張子と末尾の空白は無視して判定する．
*/
static int  tar_is_reserved_name(const char* name, size_t len)
{
    size_t n = 0;
    while (n<len && name[n]!='.') n++;
    while (n>0 && name[n-1]==' ') n--;

    char base[5];
    size_t i;
    if (n<3 || n>4) return FALSE;
    for (i=0; i<n; i++) base[i] = (char)toupper((unsigned char)name[i]);
    base[n] = '\0';

    if (n==3) {
        if (!strcmp(base, "CON") || !strcmp(base, "PRN") || !strcmp(base, "AUX") || !strcmp(base, "NUL")) return TRUE;
        return FALSE;
    }
    if ((!strncmp(base, "COM", 3) || !strncmp(base, "LPT", 3)) && base[3]>='0' && base[3]<='9') return TRUE;
    return FALSE;
}
#endif


/**
static int  tar_normalize_name(Buffer* fname, int final)

エントリ名を，展開先からの相対パスに整える．
'/' で区切った要素のうち，空の要素と "." は除く（先頭の '/' も除かれる）．Windows では '\' も区切りとする．
final が TRUE の場合（最終的に書き込む名前）は，Windows では予約デバイス名の要素の先頭に '_' を付ける．
final が FALSE の場合（元の名前の比較用の表記）は，要素の分割と除去だけを行う．

@retval 1  正常．
@retval 0  ".." など，ドットだけからなる 2文字以上の要素を含む（危険な名前）．
           final が TRUE の場合，Windows では ':' を含む要素，末尾がドットか空白の要素を含む場合も 0．
@retval JBXL_MALLOC_ERROR  メモリの確保に失敗した．
*/
static int  tar_normalize_name(Buffer* fname, int final)
{
    if (fname==NULL || fname->buf==NULL || fname->vldsz<0) return JBXL_MALLOC_ERROR;
    UNUSED(final);

#ifdef WIN32
    int i;
    for (i=0; i<fname->vldsz; i++) {
        if (fname->buf[i]=='\\') fname->buf[i] = '/';
    }
#endif
    Buffer out = make_Buffer(fname->vldsz + 16);
    if (out.buf==NULL) return JBXL_MALLOC_ERROR;

    int result = 1;
    const char* pp = (const char*)fname->buf;
    while (*pp!='\0') {
        const char* qq = pp;
        while (*qq!='\0' && *qq!='/') qq++;
        size_t nn = (size_t)(qq - pp);
        if (nn>0 && !(nn==1 && pp[0]=='.')) {
            size_t dots = 0;
            while (dots<nn && pp[dots]=='.') dots++;
            if (dots==nn) {         // "..", "..." など
                result = 0;
                break;
            }
#ifdef WIN32
            if (final && (memchr(pp, ':', nn)!=NULL || pp[nn-1]=='.' || pp[nn-1]==' ')) {
                result = 0;
                break;
            }
#endif
            if (out.vldsz>0 && cat_s2Buffer("/", &out)<0) result = JBXL_MALLOC_ERROR;
#ifdef WIN32
            if (final && result==1 && tar_is_reserved_name(pp, nn) && cat_s2Buffer("_", &out)<0) result = JBXL_MALLOC_ERROR;
#endif
            if (result==1 && cat_b2Buffer((void*)pp, &out, (int)nn)<0) result = JBXL_MALLOC_ERROR;
            if (result!=1) break;
        }
        if (*qq=='\0') break;
        pp = qq + 1;
    }

    if (result!=1) {
        free_Buffer(&out);
        return result;
    }
    free_Buffer(fname);
    *fname = out;
    return 1;
}


/**
static const char*  tar_check_raw_name(const Buffer* fname)

tar に記録された元の名前（変換前）の危険性を検査する（全てのプラットフォームで同じ規則）．
変換（filter_name）や正規化で安全な相対パスにできるもの（先頭の 1個の '/'，Windows で使えない文字，末尾の空白等）は
ここでは拒否しない（変換後の名前を tar_normalize_name(final=TRUE) で検査する）．
戻り値: NULL 問題無し．それ以外は拒否の理由．

<ul>
<li>長さが TAR_NAME_MAX を超える．</li>
<li>'/' と '\' のどちらで区切っても，ドットだけからなる 2文字以上の要素（".." 等）を含む．</li>
<li>先頭がドライブ指定（英字 + ':'．POSIX でも "a:b" 等の名前は飛ばす）．</li>
<li>先頭の 2文字が区切りで '\' を含む（"\\server"，"\\?\" 等の UNC・デバイスのパス）．
  先頭が '/' だけの連続（"//a"）は，GNU tar と同じく先頭の '/' を除いて展開先からの相対パスにする（互換）．</li>
</ul>
*/
static const char*  tar_check_raw_name(const Buffer* fname)
{
    const unsigned char* pp = fname->buf;
    int len = fname->vldsz;
    if (len>TAR_NAME_MAX) return "too long file name";
    if (len>=2 && isalpha(pp[0]) && pp[1]==':') return "drive letter";
    if (len>=2 && (pp[0]=='/' || pp[0]=='\\') && (pp[1]=='/' || pp[1]=='\\') && (pp[0]=='\\' || pp[1]=='\\')) return "UNC or device path";

    int i = 0;
    while (i<len) {
        int j = i;
        while (j<len && pp[j]!='/' && pp[j]!='\\') j++;
        int k = i;
        while (k<j && pp[k]=='.') k++;
        if (k==j && j-i>=2) return "parent directory reference";
        i = j + 1;
    }
    return NULL;
}


/**
static int  tar_check_filtered_name(const Buffer* fname)

filter_name が返した名前の契約（buf が NULL でない，0<=vldsz<=bufsz（Buffer は bufsz+1 バイトを確保する），buf[vldsz]=='\0'，途中に '\0' を含まない）を確認する．
*/
static int  tar_check_filtered_name(const Buffer* fname)
{
    if (fname->buf==NULL || fname->vldsz<0 || fname->vldsz>fname->bufsz) return FALSE;
    if (fname->buf[fname->vldsz]!='\0') return FALSE;
    if (strlen((const char*)fname->buf)!=(size_t)fname->vldsz) return FALSE;
    return TRUE;
}


////////////////////////////////////////////////////////////////////////////////////////////////
// 展開した名前の記録（1つの tar の中の，正規化後の名前の衝突の検出）
//
// 書き込みに成功したエントリの最終的な名前（Windows では ASCII の大文字・小文字を区別しない）と，元の名前の
// 比較用の表記（tar_normalize_name(final=FALSE)）を記録する．エントリ数に比例する領域だけを使う（ハッシュ表）．
//

typedef struct {
    uint64_t  hash;
    int       directory;
    char*     final;            ///< 最終的な名前
    char*     orig;             ///< 元の名前の比較用の表記
} TarNameRec;

typedef struct {
    TarNameRec** tbl;
    size_t    size;             ///< tbl の大きさ（2のべき）
    size_t    num;
} TarNameTable;


static uint64_t  tar_name_hash(const char* name)
{
    uint64_t hh = 14695981039346656037ULL;
    while (*name!='\0') {
        unsigned char cc = (unsigned char)*name++;
#ifdef WIN32
        cc = (unsigned char)toupper(cc);
#endif
        hh = (hh ^ cc) * 1099511628211ULL;
    }
    return hh;
}


static int  tar_final_name_equal(const char* a, const char* b)
{
#ifdef WIN32
    return !_stricmp(a, b);
#else
    return !strcmp(a, b);
#endif
}


static void  tar_free_name_table(TarNameTable* nt)
{
    size_t i;
    if (nt->tbl!=NULL) {
        for (i=0; i<nt->size; i++) if (nt->tbl[i]!=NULL) free(nt->tbl[i]);
        free(nt->tbl);
    }
    nt->tbl  = NULL;
    nt->size = 0;
    nt->num  = 0;
}


static TarNameRec*  tar_find_name(const TarNameTable* nt, const char* final)
{
    if (nt->tbl==NULL) return NULL;
    uint64_t hh = tar_name_hash(final);
    size_t i = (size_t)hh & (nt->size - 1);
    while (nt->tbl[i]!=NULL) {
        if (nt->tbl[i]->hash==hh && tar_final_name_equal(nt->tbl[i]->final, final)) return nt->tbl[i];
        i = (i + 1) & (nt->size - 1);
    }
    return NULL;
}


static int  tar_add_name(TarNameTable* nt, const char* final, const char* orig, int directory)
{
    size_t i;
    if (nt->tbl==NULL || (nt->num + 1)*4 > nt->size*3) {        // 負荷率 3/4 で倍にする
        size_t nsize = (nt->size==0) ? 64 : nt->size*2;
        if (nsize<nt->size || nsize>SIZE_MAX/sizeof(TarNameRec*)) return JBXL_MALLOC_ERROR;
        TarNameRec** ntbl = (TarNameRec**)calloc(nsize, sizeof(TarNameRec*));
        if (ntbl==NULL) return JBXL_MALLOC_ERROR;
        for (i=0; i<nt->size; i++) {
            TarNameRec* rec = nt->tbl[i];
            if (rec==NULL) continue;
            size_t k = (size_t)rec->hash & (nsize - 1);
            while (ntbl[k]!=NULL) k = (k + 1) & (nsize - 1);
            ntbl[k] = rec;
        }
        free(nt->tbl);
        nt->tbl  = ntbl;
        nt->size = nsize;
    }

    size_t flen = strlen(final);
    size_t olen = strlen(orig);
    if (flen>SIZE_MAX/2 - sizeof(TarNameRec) - olen - 2) return JBXL_MALLOC_ERROR;
    TarNameRec* rec = (TarNameRec*)malloc(sizeof(TarNameRec) + flen + olen + 2);
    if (rec==NULL) return JBXL_MALLOC_ERROR;
    rec->hash  = tar_name_hash(final);
    rec->directory = directory;
    rec->final = (char*)(rec + 1);
    rec->orig  = rec->final + flen + 1;
    memcpy(rec->final, final, flen + 1);
    memcpy(rec->orig,  orig,  olen + 1);

    i = (size_t)rec->hash & (nt->size - 1);
    while (nt->tbl[i]!=NULL) i = (i + 1) & (nt->size - 1);
    nt->tbl[i] = rec;
    nt->num++;
    return JBXL_NORMAL;
}


/**
static Buffer  tar_entry_name(const TarScanEntry* ent)

エントリの名前（pax の path，GNU の長い名前，ustar の prefix/name，name の順）を Buffer にする．
失敗した場合は buf==NULL．
*/
static Buffer  tar_entry_name(const TarScanEntry* ent)
{
    Buffer fname = init_Buffer();
    const Tar_Header* hd = &ent->header;

    if (ent->lname!=NULL) {
        if (ent->lname_len>(size_t)(INT_MAX - 16)) return fname;
        fname = set_Buffer((void*)ent->lname, (int)ent->lname_len);
    }
    else if (!memcmp(hd->magic, "ustar\0", 6) && hd->prefix[0]!='\0') {
        // POSIX ustar の prefix
        fname = set_Buffer((void*)hd->prefix, (int)strnlen(hd->prefix, sizeof(hd->prefix)));
        if (fname.buf==NULL || cat_s2Buffer("/", &fname)<0 ||
            cat_b2Buffer((void*)hd->name, &fname, (int)strnlen(hd->name, sizeof(hd->name)))<0) {
            free_Buffer(&fname);
        }
    }
    else {
        // name は 100Byte 全てを使用した場合 '\0' で終端しない
        fname = set_Buffer((void*)hd->name, (int)strnlen(hd->name, sizeof(hd->name)));
    }
    return fname;
}



////////////////////////////////////////////////////////////////////////////////////////////////
// 作成
//

#define  TAR_MAKE_OK         0      ///< 作成した
#define  TAR_MAKE_LINK       1      ///< 既存のリンク（リパースポイント）を経由する，または展開先の外（飛ばす）
#define  TAR_MAKE_CONFLICT   2      ///< 既存のファイル・ディレクトリの種別が合わない
#define  TAR_MAKE_STAT       3      ///< ファイルの情報を得られない
#define  TAR_MAKE_MKDIR      4      ///< ディレクトリの作成に失敗した
#define  TAR_MAKE_EXIST      5      ///< ファイルが既に存在する（上書きしない）
#define  TAR_MAKE_WRITE      6      ///< ファイルの作成・書き込みに失敗した


#ifndef WIN32

#ifndef O_CLOEXEC
    #define O_CLOEXEC 0
#endif

static int  tar_write_fd(int fd, const unsigned char* buf, size_t len)
{
    while (len>0) {
        size_t chunk = len>(size_t)(1<<30) ? (size_t)(1<<30) : len;
        ssize_t cc = write(fd, buf, chunk);
        if (cc<0) {
            if (errno==EINTR) continue;
            return FALSE;
        }
        if (cc==0) return FALSE;
        buf += cc;
        len -= (size_t)cc;
    }
    return TRUE;
}


/**
static int  tar_posix_open_dir(int dfd, const char* name, mode_t mode, int* nfd)

dfd の下の要素 name をディレクトリとして用意し（無ければ作成），O_NOFOLLOW で開いて *nfd に返す．
*/
static int  tar_posix_open_dir(int dfd, const char* name, mode_t mode, int* nfd)
{
    struct stat stbuf;
    *nfd = -1;
    if (fstatat(dfd, name, &stbuf, AT_SYMLINK_NOFOLLOW)==0) {
        if (S_ISLNK(stbuf.st_mode)) return TAR_MAKE_LINK;
        if (!S_ISDIR(stbuf.st_mode)) return TAR_MAKE_CONFLICT;
    }
    else if (errno==ENOENT) {
        if (mkdirat(dfd, name, mode)!=0 && errno!=EEXIST) return TAR_MAKE_MKDIR;
    }
    else {
        return TAR_MAKE_STAT;
    }

    int fd = openat(dfd, name, O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if (fd<0) {
        if (errno==ELOOP) return TAR_MAKE_LINK;         // 検査の後にシンボリックリンクに置き換えられた
        if (errno==ENOTDIR) return TAR_MAKE_CONFLICT;
        return TAR_MAKE_MKDIR;
    }
    *nfd = fd;
    return TAR_MAKE_OK;
}


/**
static int  tar_posix_make(int root, const char* rel, int directory, const unsigned char* data, size_t len, const TarExtractOption* opt)

展開先 root の下に相対パス rel（正規化済み．'/' 区切り，空の要素，".", ".." を含まない）を作成する．
*/
static int  tar_posix_make(int root, const char* rel, int directory, const unsigned char* data, size_t len, const TarExtractOption* opt)
{
    size_t rlen = strlen(rel);
    char* wrk = (char*)malloc(rlen + 1);
    if (wrk==NULL) return JBXL_MALLOC_ERROR;
    memcpy(wrk, rel, rlen + 1);

    int dfd = dup(root);
    if (dfd<0) {
        free(wrk);
        return TAR_MAKE_STAT;
    }

    int result = TAR_MAKE_OK;
    char* part = wrk;
    char* next = strchr(part, '/');
    while (next!=NULL) {                // 中間のディレクトリ
        *next++ = '\0';
        int nfd = -1;
        result = tar_posix_open_dir(dfd, part, opt->dir_mode, &nfd);
        if (result!=TAR_MAKE_OK) break;
        close(dfd);
        dfd = nfd;
        part = next;
        next = strchr(part, '/');
    }

    if (result==TAR_MAKE_OK) {
        if (directory) {
            int nfd = -1;
            result = tar_posix_open_dir(dfd, part, opt->dir_mode, &nfd);
            if (nfd>=0) close(nfd);
        }
        else {
            struct stat stbuf;
            int exist = FALSE;
            if (fstatat(dfd, part, &stbuf, AT_SYMLINK_NOFOLLOW)==0) {
                if (S_ISLNK(stbuf.st_mode)) result = TAR_MAKE_LINK;
                else if (!S_ISREG(stbuf.st_mode)) result = TAR_MAKE_CONFLICT;     // ディレクトリ，FIFO，デバイスなど
                else if (!opt->overwrite) result = TAR_MAKE_EXIST;
                else exist = TRUE;
            }
            else if (errno!=ENOENT) {
                result = TAR_MAKE_STAT;
            }

            if (result==TAR_MAKE_OK && !exist) {
                // 新規作成（排他的）．失敗した場合は作成したファイルを削除する
                int fd = openat(dfd, part, O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC, opt->file_mode);
                if (fd<0) {
                    result = (errno==EEXIST) ? TAR_MAKE_EXIST : TAR_MAKE_WRITE;
                }
                else {
                    int ok = tar_write_fd(fd, data, len);
                    if (close(fd)!=0) ok = FALSE;
                    if (!ok) {
                        unlinkat(dfd, part, 0);
                        result = TAR_MAKE_WRITE;
                    }
                }
            }
            else if (result==TAR_MAKE_OK && exist) {
                // 置き換え．同じディレクトリに一時ファイルを排他的に作成して書き込み，成功した後に rename する
                char tmp[32];
                int  fd = -1;
                int  i;
                for (i=0; i<TAR_TEMP_RETRY && fd<0; i++) {
                    char* rnd = randstr(12);
                    if (rnd==NULL) break;
                    snprintf(tmp, sizeof(tmp), ".tar_%s.tmp", rnd);
                    free(rnd);
                    fd = openat(dfd, tmp, O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC, opt->file_mode);
                    if (fd<0 && errno!=EEXIST) break;
                }
                if (fd<0) {
                    result = TAR_MAKE_WRITE;
                }
                else {
                    int ok = tar_write_fd(fd, data, len);
                    if (close(fd)!=0) ok = FALSE;
                    if (ok && renameat(dfd, tmp, dfd, part)!=0) ok = FALSE;
                    if (!ok) {
                        unlinkat(dfd, tmp, 0);
                        result = TAR_MAKE_WRITE;
                    }
                }
            }
        }
    }

    close(dfd);
    free(wrk);
    return result;
}


#else   // WIN32


/**
static int  tar_win_check_path(const char* base, const char* rel, int directory, int* exist)

展開先 base（'/' で終わる）の下の相対パス rel を，先頭の要素から調べる．

@retval TAR_MAKE_OK  問題無し（存在しない要素以降は調べない）．*exist に最後の要素が存在するかを返す．
@retval TAR_MAKE_LINK      既存のシンボリックリンク，ジャンクションなどのリパースポイントを経由する
@retval TAR_MAKE_CONFLICT  既存のファイルとディレクトリの種別が合わない
@retval TAR_MAKE_STAT      ファイルの情報を得られない（存在しない場合を除く）
@retval JBXL_MALLOC_ERROR  メモリの確保に失敗した
*/
static int  tar_win_check_path(const char* base, const char* rel, int directory, int* exist)
{
    Buffer path = make_Buffer_bystr(base);
    if (path.buf==NULL) return JBXL_MALLOC_ERROR;

    *exist = FALSE;
    int result = TAR_MAKE_OK;
    const char* pp = rel;
    while (*pp!='\0' && result==TAR_MAKE_OK) {
        const char* qq = pp;
        while (*qq!='\0' && *qq!='/') qq++;
        if (cat_b2Buffer((void*)pp, &path, (int)(qq - pp))<0) {
            result = JBXL_MALLOC_ERROR;
            break;
        }
        int last = (*qq=='\0');
        DWORD attr = GetFileAttributesA((char*)path.buf);
        if (attr==INVALID_FILE_ATTRIBUTES) {
            DWORD err = GetLastError();
            if (err!=ERROR_FILE_NOT_FOUND && err!=ERROR_PATH_NOT_FOUND) result = TAR_MAKE_STAT;
            break;
        }
        if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
            result = TAR_MAKE_LINK;
            break;
        }
        int isdir = (attr & FILE_ATTRIBUTE_DIRECTORY) ? TRUE : FALSE;
        if (!last && !isdir) result = TAR_MAKE_CONFLICT;
        else if (last && isdir!=directory) result = TAR_MAKE_CONFLICT;
        if (last) {
            if (result==TAR_MAKE_OK) *exist = TRUE;
            break;
        }
        if (cat_s2Buffer("/", &path)<0) {
            result = JBXL_MALLOC_ERROR;
            break;
        }
        pp = qq + 1;
    }

    free_Buffer(&path);
    return result;
}


/**
static int  tar_win_is_inside_path(const char* base, const char* path)

Windows のパス解釈（GetFullPathName）の後でも，path が base の内部を指しているか？
*/
static int  tar_win_is_inside_path(const char* base, const char* path)
{
    DWORD blen = GetFullPathNameA(base, 0, NULL, NULL);
    DWORD plen = GetFullPathNameA(path, 0, NULL, NULL);
    if (blen==0 || plen==0) return FALSE;

    char* fbase = (char*)malloc((size_t)blen + 2);
    char* fpath = (char*)malloc((size_t)plen + 1);
    int inside = FALSE;
    if (fbase!=NULL && fpath!=NULL) {
        DWORD bl = GetFullPathNameA(base, blen, fbase, NULL);
        DWORD pl = GetFullPathNameA(path, plen, fpath, NULL);
        if (bl>0 && bl<blen && pl>0 && pl<plen) {
            if (fbase[bl-1]!='\\') {
                fbase[bl++] = '\\';
                fbase[bl] = '\0';
            }
            if (pl>bl && !_strnicmp(fpath, fbase, bl)) inside = TRUE;
        }
    }
    if (fbase!=NULL) free(fbase);
    if (fpath!=NULL) free(fpath);
    return inside;
}


/**
static int  tar_win_write_new(const char* path, const unsigned char* buf, size_t len)

path を排他的に作成（CREATE_NEW）して書き込む．書き込みに失敗した場合は削除する．

@retval TAR_MAKE_OK
@retval TAR_MAKE_EXIST（既に存在する）
@retval TAR_MAKE_WRITE

*/
static int  tar_win_write_new(const char* path, const unsigned char* buf, size_t len)
{
    HANDLE hd = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hd==INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err==ERROR_FILE_EXISTS || err==ERROR_ALREADY_EXISTS) return TAR_MAKE_EXIST;
        return TAR_MAKE_WRITE;
    }
    int ok = TRUE;
    while (len>0 && ok) {
        DWORD chunk = len>(size_t)(1<<30) ? (DWORD)(1<<30) : (DWORD)len;
        DWORD done = 0;
        if (!WriteFile(hd, buf, chunk, &done, NULL) || done==0) ok = FALSE;
        else {
            buf += done;
            len -= done;
        }
    }
    if (!CloseHandle(hd)) ok = FALSE;
    if (!ok) {
        DeleteFileA(path);
        return TAR_MAKE_WRITE;
    }
    return TAR_MAKE_OK;
}


/*
static int  tar_win_check_root(const char* base, int nofollow)

展開先 base（'/' 区切りで '/' で終わる）自身を，最初の書き込みの前に検査する．
- 存在しない，またはディレクトリでない（既存の通常ファイル等）場合はエラー．
- nofollow が TRUE で，base 自身がリパースポイント（シンボリックリンク，ジャンクション，マウントポイント等）の場合はエラー．
  FALSE の場合は，POSIX と同じく展開先自身のリンクは信用する．base より上位のパスの要素は検査しない（信用する）．
- 末尾の '/' は除いて調べる（リンク自身の属性を得るため）．ただし，ドライブのルート（"C:/"）と UNC の共有のルート
  （"//server/share/"）では除かない．

@retval JBXL_NORMAL
@retval JBXL_DIR_OPEN_ERROR
@retval JBXL_MALLOC_ERROR
*/
static int  tar_win_check_root(const char* base, int nofollow)
{
    Buffer path = make_Buffer_bystr(base);
    if (path.buf==NULL) return JBXL_MALLOC_ERROR;

    int len = path.vldsz;
    int keep = FALSE;
    if (len==3 && isalpha(path.buf[0]) && path.buf[1]==':') keep = TRUE;          // "C:/"
    else if (len>2 && path.buf[0]=='/' && path.buf[1]=='/') {                       // "//server/share/" ?
        int i, sep = 0;
        for (i=2; i<len-1; i++) if (path.buf[i]=='/') sep++;
        if (sep<=1) keep = TRUE;
    }
    if (!keep && len>1 && path.buf[len-1]=='/') path.buf[--path.vldsz] = '\0';

    int ret = JBXL_NORMAL;
    DWORD attr = GetFileAttributesA((char*)path.buf);
    if (attr==INVALID_FILE_ATTRIBUTES) {
        PRINT_MESG("tar_tool: ERROR: extract directory does not exist or cannot be accessed (%lu). [%s]\n", (unsigned long)GetLastError(), (char*)path.buf);
        ret = JBXL_DIR_OPEN_ERROR;
    }
    else if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        PRINT_MESG("tar_tool: ERROR: extract directory is not a directory. [%s]\n", (char*)path.buf);
        ret = JBXL_DIR_OPEN_ERROR;
    }
    else if (nofollow && (attr & FILE_ATTRIBUTE_REPARSE_POINT)) {
        PRINT_MESG("tar_tool: ERROR: extract directory is a reparse point (symbolic link, junction, etc.). [%s]\n", (char*)path.buf);
        ret = JBXL_DIR_OPEN_ERROR;
    }
    free_Buffer(&path);
    return ret;
}


static int  tar_win_make(const char* base, const char* rel, int directory, const unsigned char* data, size_t len, const TarExtractOption* opt)
{
    Buffer path = make_Buffer_bystr(base);
    if (path.buf==NULL || cat_s2Buffer(rel, &path)<0) {
        free_Buffer(&path);
        return JBXL_MALLOC_ERROR;
    }

    int exist = FALSE;
    int result = tar_win_check_path(base, rel, directory, &exist);
    if (result==TAR_MAKE_OK && !tar_win_is_inside_path(base, (char*)path.buf)) result = TAR_MAKE_LINK;
    if (result!=TAR_MAKE_OK) {
        free_Buffer(&path);
        return result;
    }

    if (directory) {
        if (mkdirp((char*)path.buf, opt->dir_mode)<0) result = TAR_MAKE_MKDIR;
        free_Buffer(&path);
        return result;
    }

    // 親ディレクトリ
    int idx = path.vldsz - 1;
    while (idx>0 && path.buf[idx]!='/') idx--;
    Buffer dir = set_Buffer(path.buf, idx + 1);
    if (dir.buf==NULL) {
        free_Buffer(&path);
        return JBXL_MALLOC_ERROR;
    }
    if (mkdirp((char*)dir.buf, opt->dir_mode)<0) result = TAR_MAKE_MKDIR;

    if (result==TAR_MAKE_OK && !exist) {
        result = tar_win_write_new((char*)path.buf, data, len);
    }
    else if (result==TAR_MAKE_OK && exist) {
        if (!opt->overwrite) {
            result = TAR_MAKE_EXIST;
        }
        else {
            // 同じディレクトリの一時ファイルに書いてから置き換える
            result = TAR_MAKE_WRITE;
            int i;
            for (i=0; i<TAR_TEMP_RETRY; i++) {
                char* rnd = randstr(12);
                if (rnd==NULL) break;
                Buffer tmp = dup_Buffer(dir);
                int ng = (tmp.buf==NULL || cat_s2Buffer(".tar_", &tmp)<0 || cat_s2Buffer(rnd, &tmp)<0 || cat_s2Buffer(".tmp", &tmp)<0);
                free(rnd);
                if (ng) {
                    free_Buffer(&tmp);
                    break;
                }
                int ret = tar_win_write_new((char*)tmp.buf, data, len);
                if (ret==TAR_MAKE_EXIST) {
                    free_Buffer(&tmp);
                    continue;
                }
                if (ret==TAR_MAKE_OK) {
                    if (MoveFileExA((char*)tmp.buf, (char*)path.buf, MOVEFILE_REPLACE_EXISTING)) result = TAR_MAKE_OK;
                    else DeleteFileA((char*)tmp.buf);
                }
                free_Buffer(&tmp);
                break;
            }
        }
    }

    free_Buffer(&dir);
    free_Buffer(&path);
    return result;
}

#endif  // WIN32



////////////////////////////////////////////////////////////////////////////////////////////////
// 展開
//

/**
void  tar_init_extract_option(TarExtractOption* opt, mode_t dir_mode)

展開のオプションを初期化する．
file_mode は dir_mode & 0666，overwrite と root_nofollow は FALSE，make_root は TRUE，コールバックは NULL になる．

@param[out] opt       初期化するオプション．NULL なら何もしない
@param      dir_mode  作成するディレクトリのパーミッション
*/
void  tar_init_extract_option(TarExtractOption* opt, mode_t dir_mode)
{
    if (opt==NULL) return;
    memset(opt, 0, sizeof(TarExtractOption));
    opt->dir_mode  = dir_mode;
    opt->file_mode = dir_mode & 0666;
    opt->overwrite = FALSE;
    opt->make_root = TRUE;
    opt->root_nofollow = FALSE;
}


/**
int  tar_extract_data(Buffer tardata, const char* dir, TarExtractOption* opt)

tar データを dir の下に展開する．先に tar_count_files() で全体を検証し，壊れたデータでは何も書き込まない．

展開先の外を指す名前，危険な名前（ファイル先頭の説明を参照），既存のリンクを経由する名前，未対応の種別（リンク，
デバイスなど）のエントリは，警告を出して飛ばす（opt->skipped．エラーにはしない）．作成・書き込みに失敗したエントリ，
既存の種別が合わないエントリ，overwrite が FALSE で既に存在するファイル，1つの tar の中で異なる元の名前が同じ名前に
変換されたエントリ（後のエントリ）があれば，残りのエントリを展開した後に JBXL_FILE_WRITE_ERROR を返す．
失敗やキャンセルの場合も，それまでに展開したファイルは削除しない．

@param  tardata  解凍した tar データ．関数内では変更しない．
@param  dir      展開先のディレクトリ．展開先自身は信用する（make_root が TRUE なら作成し，root_nofollow が FALSE なら
                 シンボリックリンク（Windows ではリパースポイント）でもよい）．make_root が FALSE の場合，存在しなければ
                 作成せずに JBXL_DIR_OPEN_ERROR を返す．dir より上位のパスの要素は検査しない．
@param  opt      オプション．NULL の場合は tar_init_extract_option(opt, 0750) と同じ．
                 結果（extracted, skipped, failed）は opt に設定される．

@retval JBXL_NORMAL            正常終了（飛ばしたエントリがあってもよい）．
@retval JBXL_CANCEL            on_step によってキャンセルされた．
@retval JBXL_FILE_WRITE_ERROR  作成・書き込みに失敗したエントリがある．
@retval JBXL_MALLOC_ERROR      メモリの確保に失敗した．展開を中止した．
@retval JBXL_DIR_MAKE_ERROR    展開先のディレクトリを作成できない．
@retval JBXL_DIR_OPEN_ERROR    展開先のディレクトリを開けない，存在しない，ディレクトリでない，root_nofollow が TRUE で
                               リンク（リパースポイント）である．
@retval JBXL_ARGS_ERROR        filter_name が契約に反する Buffer を返した（不正な引数の場合も）．
@retval その他の負数           不正な引数，壊れたデータ（tar_count_files() の戻り値），filter_name の戻り値など．
*/
int  tar_extract_data(Buffer tardata, const char* dir, TarExtractOption* opt)
{
    TarExtractOption defopt;
    if (opt==NULL) {
        tar_init_extract_option(&defopt, 0750);
        opt = &defopt;
    }
    opt->extracted = 0;
    opt->skipped   = 0;
    opt->failed    = 0;

    if (dir==NULL || dir[0]=='\0') {
        PRINT_MESG("tar_extract_data: ERROR: extract directory is not specified\n");
        return JBXL_ARGS_ERROR;
    }
    int ret = tar_count_files(tardata);
    if (ret<0) return ret;

    // 展開先（'/' で終わる）
    Buffer base = make_Buffer_bystr(dir);
    if (base.buf==NULL) return JBXL_MALLOC_ERROR;
#ifdef WIN32
    { int i; for (i=0; i<base.vldsz; i++) if (base.buf[i]=='\\') base.buf[i] = '/'; }
#endif
    while (base.vldsz>1 && base.buf[base.vldsz-1]=='/') base.buf[--base.vldsz] = '\0';
    if (cat_s2Buffer("/", &base)<0) {
        free_Buffer(&base);
        return JBXL_MALLOC_ERROR;
    }

    if (opt->make_root) {
        ret = mkdirp((char*)base.buf, opt->dir_mode);
        if (ret<0) {
            PRINT_MESG("tar_extract_data: ERROR: failed to create directory %s (%d)\n", (char*)base.buf, ret);
            free_Buffer(&base);
            return JBXL_DIR_MAKE_ERROR;
        }
    }
#ifndef WIN32
    // 末尾の '/' があると O_NOFOLLOW でもシンボリックリンクを辿るので，末尾の '/' を除いて開く（"/" はそのまま）
    if (base.vldsz>1) base.buf[base.vldsz-1] = '\0';
    int root = open((char*)base.buf, O_RDONLY|O_DIRECTORY|O_CLOEXEC|(opt->root_nofollow ? O_NOFOLLOW : 0));
    if (base.vldsz>1) base.buf[base.vldsz-1] = '/';
    if (root<0) {
        PRINT_MESG("tar_extract_data: ERROR: failed to open directory %s\n", (char*)base.buf);
        free_Buffer(&base);
        return JBXL_DIR_OPEN_ERROR;
    }
#else
    // 最初の書き込みの前に，展開先自身が既存のディレクトリであることを確認する（make_root が FALSE なら作成しない）
    ret = tar_win_check_root((char*)base.buf, opt->root_nofollow);
    if (ret<0) {
        PRINT_MESG("tar_extract_data: ERROR: invalid extract directory %s (%d)\n", (char*)base.buf, ret);
        free_Buffer(&base);
        return ret;
    }
#endif

    TarScanState st;
    st.buf   = tardata.buf;
    st.total = (size_t)tardata.vldsz;
    st.pos   = 0;

    TarNameTable names;
    memset(&names, 0, sizeof(names));

    int  result   = JBXL_NORMAL;
    int  canceled = FALSE;

    while (TRUE) {
        TarScanEntry ent;
        if (tar_scan_next(&st, &ent)!=TAR_SCAN_ENTRY) break;   // 検証済み

        // 元の名前（tar に記録された名前）の検査と比較用の表記
        Buffer raw = tar_entry_name(&ent);
        if (raw.buf==NULL) {
            result = JBXL_MALLOC_ERROR;
            break;
        }
        const char* reason = tar_check_raw_name(&raw);
        Buffer orig  = init_Buffer();
        Buffer fname = init_Buffer();
        int safe = 0;
        if (reason==NULL) {
            orig = dup_Buffer(raw);
            if (orig.buf==NULL) safe = JBXL_MALLOC_ERROR;
            else {
                safe = tar_normalize_name(&orig, FALSE);
                if (safe==0) reason = "parent directory reference";
            }
        }

        // 変換（filter_name）と変換後の名前の検査
        if (safe==1) {
            fname = dup_Buffer(raw);
            if (fname.buf==NULL) safe = JBXL_MALLOC_ERROR;
            else if (opt->filter_name!=NULL) {
                ret = opt->filter_name(&fname, opt->ctx);
                if (ret<0) safe = ret;
                else if (fname.buf==NULL) safe = JBXL_MALLOC_ERROR;
                else if (!tar_check_filtered_name(&fname)) {
                    PRINT_MESG("tar_extract_data: ERROR: filter_name returned an invalid buffer. [%s]\n", (char*)raw.buf);
                    safe = JBXL_ARGS_ERROR;
                }
            }
            if (safe==1) {
                safe = tar_normalize_name(&fname, TRUE);
                if (safe==0) reason = "unsafe name after conversion";
            }
        }
        if (safe<0) {
            free_Buffer(&raw);
            free_Buffer(&orig);
            free_Buffer(&fname);
            result = safe;
            break;
        }

        if (ent.type==TAR_TYPE_OTHER) {
            PRINT_MESG("tar_extract_data: WARNING: unsupported entry type \"%c\" is skipped. [%s]\n", ent.header.typeflag[0], (char*)raw.buf);
            opt->skipped++;
        }
        else if (safe==0) {
            if (fname.buf!=NULL) {
                PRINT_MESG("tar_extract_data: WARNING: unsafe file name is skipped (%s). [%s] -> [%s]\n", reason, (char*)raw.buf, (char*)fname.buf);
            }
            else {
                PRINT_MESG("tar_extract_data: WARNING: unsafe file name is skipped (%s). [%s]\n", reason, (char*)raw.buf);
            }
            opt->skipped++;
        }
        else if (fname.vldsz<=0) {
            if (ent.type!=TAR_TYPE_DIR) {           // "./" などのディレクトリは展開先自身
                PRINT_MESG("tar_extract_data: WARNING: empty file name is skipped. [%s]\n", (char*)raw.buf);
                opt->skipped++;
            }
        }
        else {
            int directory = (ent.type==TAR_TYPE_DIR);
            // 1つの tar の中で，異なる元の名前が同じ最終的な名前になる場合は衝突（先のエントリを残し，後のエントリは書かない）．
            // ディレクトリどうしは内容が無いので統合する（中のファイルはそれぞれ検査される）．
            TarNameRec* rec = tar_find_name(&names, (char*)fname.buf);
            if (rec!=NULL && strcmp(rec->orig, (char*)orig.buf) && !(rec->directory && directory)) {
                PRINT_MESG("tar_extract_data: ERROR: different entries are converted to the same name. [%s] [%s] -> [%s%s]\n",
                                                                rec->orig, (char*)orig.buf, (char*)base.buf, (char*)fname.buf);
                opt->failed++;
            }
            else {
                DEBUG_MODE PRINT_MESG("tar_extract_data: %s %s%s\n", directory ? "Creating" : "Extracting", (char*)base.buf, (char*)fname.buf);
#ifndef WIN32
                int mk = tar_posix_make(root, (char*)fname.buf, directory, &tardata.buf[ent.data], ent.len, opt);
#else
                int mk = tar_win_make((char*)base.buf, (char*)fname.buf, directory, &tardata.buf[ent.data], ent.len, opt);
#endif
                if (mk==TAR_MAKE_OK && rec==NULL) {
                    int ar = tar_add_name(&names, (char*)fname.buf, (char*)orig.buf, directory);
                    if (ar<0) mk = ar;
                }
                if (mk<0) {
                    free_Buffer(&raw);
                    free_Buffer(&orig);
                    free_Buffer(&fname);
                    result = mk;
                    break;
                }
                switch (mk) {
                  case TAR_MAKE_OK:
                    if (opt->extracted<INT_MAX) opt->extracted++;
                    if (opt->on_entry!=NULL) {
                        opt->on_entry((char*)fname.buf, directory ? TAR_ENTRY_TYPE_DIR : TAR_ENTRY_TYPE_FILE, directory ? 0 : ent.len, opt->ctx);
                    }
                    break;
                  case TAR_MAKE_LINK:
                    PRINT_MESG("tar_extract_data: WARNING: file name via link or outside of the directory is skipped. [%s%s]\n", (char*)base.buf, (char*)fname.buf);
                    opt->skipped++;
                    break;
                  case TAR_MAKE_CONFLICT:
                    PRINT_MESG("tar_extract_data: ERROR: existing file or directory conflicts with the entry. [%s%s]\n", (char*)base.buf, (char*)fname.buf);
                    opt->failed++;
                    break;
                  case TAR_MAKE_STAT:
                    PRINT_MESG("tar_extract_data: ERROR: failed to get the file information. [%s%s]\n", (char*)base.buf, (char*)fname.buf);
                    opt->failed++;
                    break;
                  case TAR_MAKE_MKDIR:
                    PRINT_MESG("tar_extract_data: ERROR: failed to create directory. [%s%s]\n", (char*)base.buf, (char*)fname.buf);
                    opt->failed++;
                    break;
                  case TAR_MAKE_EXIST:
                    PRINT_MESG("tar_extract_data: ERROR: file already exists. not overwritten. [%s%s]\n", (char*)base.buf, (char*)fname.buf);
                    opt->failed++;
                    break;
                  default:
                    PRINT_MESG("tar_extract_data: ERROR: failed to write file. [%s%s]\n", (char*)base.buf, (char*)fname.buf);
                    opt->failed++;
                    break;
                }
            }
        }
        free_Buffer(&raw);
        free_Buffer(&orig);
        free_Buffer(&fname);

        if (opt->on_step!=NULL && opt->on_step(opt->ctx)!=0) {
            canceled = TRUE;
            break;
        }
    }

    tar_free_name_table(&names);
#ifndef WIN32
    close(root);
#endif
    free_Buffer(&base);

    if (result==JBXL_MALLOC_ERROR) {
        PRINT_MESG("tar_extract_data: ERROR: memory allocation error. extracting is aborted\n");
    }
    if (opt->skipped>0) PRINT_MESG("tar_extract_data: WARNING: %d entries are skipped\n", opt->skipped);
    if (result<0) return result;
    if (canceled) return JBXL_CANCEL;
    if (opt->failed>0) {
        PRINT_MESG("tar_extract_data: ERROR: failed to extract %d entries\n", opt->failed);
        return JBXL_FILE_WRITE_ERROR;
    }
    return JBXL_NORMAL;
}



////////////////////////////////////////////////////////////////////////////////////////////////
// 互換用
//

/**
void  extract_tTar(Buffer tardata, Buffer prefix, mode_t mode)

tar データを prefix の下に展開する（従来の API）．結果を知る必要がある場合は tar_extract_data() を使う．

従来どおり，展開先 prefix は既存のディレクトリでなければならず（作成しない．シンボリックリンクも不可），
既存のファイルは上書きしない．ディレクトリは mode，ファイルは mode & 0666 で作成する．
従来との違い: 展開の前に全体を検証し，壊れた tar では何も書き込まない．Windows でも展開する．

@param  tardata  tar のデータ
@param  prefix   展開先のディレクトリ．buf が NULL なら何もしない
@param  mode     作成するディレクトリのパーミッション
*/
void  extract_tTar(Buffer tardata, Buffer prefix, mode_t mode)
{
    if (prefix.buf==NULL) return;

    TarExtractOption opt;
    tar_init_extract_option(&opt, mode);
    opt.make_root     = FALSE;
    opt.root_nofollow = TRUE;
    opt.overwrite     = FALSE;

    int ret = tar_extract_data(tardata, (char*)prefix.buf, &opt);
    if (ret<0) {
        PRINT_MESG("WARNING: extract_tTar: failed to extract tar data (%d).\n", ret);
    }
}


/**
void  extract_tTar_file(const char* fn)

未実装（従来どおり何もしない）．

@param  fn  tar のファイル名（使用しない）
*/
void  extract_tTar_file(const char* fn)
{
    UNUSED(fn);
    return;
}
