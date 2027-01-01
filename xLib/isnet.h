#ifndef  __JBXL_INFO_SYSTEM_NET_H_
#define  __JBXL_INFO_SYSTEM_NET_H_

/**
@brief   ISNET プロトコル (認証，鍵交換，暗号化通信) のヘッダ．サーバ側とクライアント側のヘッダを取り込む
@file    isnet.h
@author  Fumi.Iseki (C)

@par プロトコルコマンド
@b HELLO:   接続を確認
@b BYE:     クライアントからの切断
@b USERID:  サーバにユーザID を送る．
@b NOCHLNG: チャレンジキーを使用しない．
@b PASSWD:  サーバにパスワードを送る
@b KEYEX:   暗号化のためのキーをサーバと交換する．DH のみ（RSA は未実装でエラー 162）
@b CRYPT:   使用する暗号方式をサーバに通知する．現在はまだ，AES128CBC, 3DES3CBC のみサポート

@par サーバのコマンド受信ループ（ライブラリの外で実装する）への要件
command_*() の戻り値の意味はコマンドごとに異なる（各関数の説明を参照）．全コマンドに共通の規則は無い．
例えば command_HELLO()，command_BYE() は，成功すると OK の送信バイト数（正の値）を返す．
次の点は，暗号状態（共有鍵・暗号方式）を切り替える経路についての要件である．
<ul>
<li>command_KEYEX() の SPKI と command_CRYPT() が JBXL_NET_SEND_ERROR を返した場合は，OK を送れず，
  クライアントと暗号状態が食い違っている可能性がある．接続を終了すること（暗号状態は切り替えていない）．</li>
<li>command_KEYEX() の SPKI がその他の負の値を返した場合は，クライアントの SPKI を受信できなかった（長すぎる，時間切れを含む）．
  接続を終了すること（ソケットの送受信は既に止めてある．close() は呼び出し側で行う）．</li>
<li>暗号化中の受信で get_plain_message()／get_plain_sBuffer() が buf==NULL を返した場合は，不正なメッセージとして接続を終了すること．</li>
</ul>
*/

#include "password.h"
#include "cipher.h"
#include "xtools.h"

#include "dh_tool.h"
#include "ssl_tool.h"
#include "ldap_tool.h"


#ifdef  ENABLE_SSL


// サーバ側でのコマンド受信処理
Buffer get_command(Buffer);
Buffer get_operand(Buffer);
Buffer get_comment(Buffer);


#include "isnet_server.h"

#include "isnet_client.h"


#endif      // ENABLE_SSL
#endif      // __JBXL_INFO_SYSTEM_NET_H_

