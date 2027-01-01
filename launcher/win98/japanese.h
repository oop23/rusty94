#pragma once
#include <cwchar>
#include <map>
#include <string>
// The launcher's third language, as in the game (src/japanese.h): looked up by the English, and what is not here simply stays English.
// The letters are those of MS UI Gothic, which every Windows has and which the Japanese Windows 98 wrote its windows in; nothing of it is shipped.
inline const wchar_t* japanese(const wchar_t* en) {
    static const std::map<std::wstring, const wchar_t*> t{
        { L"&Play", L"プレイ(&P)" }, { L"Start Rusty '94 Gold.", L"Rusty '94 Gold を始めます。" },
        { L"&Settings...", L"設定(&S)..." }, { L"Language, graphics and sound.", L"言語、画面、サウンド" },
        { L"The MS-DOS edition of 1994.", L"1994年のMS-DOS版" },
        { L"Ma&nual", L"マニュアル(&N)" }, { L"Read the manual (PDF).", L"説明書を読む(英語PDF)" },
        { L"&Install...", L"インストール(&I)" }, { L"Install or add components.", L"インストール、機能の追加" },
        { L"&Uninstall...", L"削除(&U)..." }, { L"Remove the game.", L"ゲームを削除します。" },
        { L"&Browse", L"参照(&B)" }, { L"View the files on the disc.", L"ディスクの中を見ます。" }, { L"E&xit", L"終了(&X)" },
        { L"Up&date...", L"更新(&D)..." }, { L"Look for a new version.", L"新しい版を確認します。" },
        { L"&Game folder", L"フォルダ(&G)" }, { L"The game's files and your saves.", L"ゲームとセーブデータ" },
        { L"Not installed", L"インストールされていません" }, { L"Installed in: ", L"インストール先: " }, { L"New version: ", L"新しいバージョン: " },
        { L"Rusty '94 Gold Settings", L"Rusty '94 Gold の設定" }, { L"Language and Display", L"言語と画面" }, { L"Sound", L"サウンド" }, { L"Cancel", L"キャンセル" },
        { L"Language:", L"言語:" }, { L"Graphics:", L"グラフィック:" }, { L"Screen shape:", L"画面の比率:" }, { L"Window:", L"ウィンドウ:" }, { L"Monitor lines:", L"走査線:" }, { L"Music:", L"音楽:" }, { L"Sound effects:", L"効果音:" },
        { L"Ultra-HiRez, 400 lines", L"Ultra-HiRez、400ライン" }, { L"Classic, 200 lines", L"クラシック、200ライン" }, { L"Wide", L"ワイド" }, { L"Normal", L"標準" }, { L"Largest", L"最大化" }, { L"Full screen", L"全画面" },
        { L"Off", L"なし" }, { L"On", L"あり" }, { L"CD soundtrack", L"CDサウンドトラック" }, { L"Same as the music", L"音楽と同じ" },
        { L"The settings cannot be saved in this folder.", L"このフォルダには設定を保存できません。" },
        { L" Update", L" の更新" }, { L"Checking for a new version...", L"新しいバージョンを確認しています..." },
        { L"The server does not answer. Please try again later.", L"サーバーから応答がありません。しばらくしてからもう一度お試しください。" },
        { L"You have the newest version of the game.", L"お使いのゲームは最新版です。" }, { L"A new version of the game is available.", L"ゲームの新しいバージョンがあります。" },
        { L"Installed: ", L"現在: " }, { L"     Newest: ", L"     最新: " }, { L"     Download: ", L"     サイズ: " }, { L"What is new:", L"変更点(英語):" },
        { L"Check for a new version when this window &opens", L"起動時に新しいバージョンを確認する(&O)" }, { L"&Update", L"更新(&U)" }, { L"Not Now", L"後で" },
        { L"Saving:", L"保存中:" }, { L" from ", L"  配布元: " }, { L"Estimated time left:", L"残り時間:" }, { L"Download to:", L"保存先:" }, { L"Transfer rate:", L"転送速度:" },
        { L"%d min %d sec", L"%d 分 %d 秒" }, { L"%d sec", L"%d 秒" }, { L"%.1f of %.1f MB copied", L"%.1f / %.1f MB" }, { L"% of ", L"% - " }, { L" Completed", L" 完了" },
        { L"The update could not be downloaded, or it does not match its checksum. Nothing has been changed.", L"更新をダウンロードできなかったか、チェックサムが一致しません。何も変更されていません。" },
    };
    const auto i = t.find(en); return i == t.end() ? en : i->second;
}
