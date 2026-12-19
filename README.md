# Hidamari (ヒダマリ) - 温かいリズムボックス

暖かくて簡素な、丸くて短いアナログ音の、内蔵リズム選択式リズムボックス。木目の箱に、生成りのつまみと淡い液晶風の窓。リバーブは控えめ。
BedroomLab / プラグインコード Hdmr / VST3 + Standalone

## 特徴
- 16種類の内蔵リズム(A/B の2バリエーション)
- FEEL: AHEAD / JUST / BEHIND / LAID BACK / DRAG(後ノリ・レイドバックを選べる)。DEPTH つまみで深さ調整
- 8つの楽器(KICK, SNARE, HAT, CYMBAL, CLAVES, MARACAS, CONGA, BELL)。TUNE / DECAY / LEVEL / MUTE
- 12種類のキット(warm / dusty / toy / room)
- WARM / WOBBLE / ROT / CHEAP / HISS / MUFFLE と、エコー・リバーブ
- MIDI LEARN(CC とノート)、MIDI 出力、パターンの MIDI ドラッグ書き出し
- SEQ ON/OFF で内蔵の音だけを止められる(DAW の MIDI との二重鳴り防止)

## 設定の保存先
MIDI LEARN: %APPDATA%\BedroomLab\Hidamari\midi-map.xml

## アナログの温かみ(実機の回路を手本にした音の作り)
- キック・スネア・コンガ・クラベスは、叩くと短く鳴る「共振回路」。強く鳴るほど音程がわずかに上がり、波形は少し偏ってひずむ
- ハット・シンバル・カウベルは、周波数のばらばらな矩形波(部品の誤差 ±5% 入り)を重ねた金属音を、帯域フィルターに通す
- たくさん鳴ると電源が少し沈んで、全体がわずかにへこむ。音が鳴っている間だけ、ごく小さな回路ノイズが乗る
- 強弱は小さめ(3段階の幅を狭くしてある)
- 鳴らすたびに音程・長さ・強さがほんの少しだけゆらぐ(古い回路の部品のばらつき)
- 高い音域を抑え、WARM の初期値を高め、エコーとリバーブの初期値はごく小さめ

## 注意(推測で決めたもの)
プラグイン名 Hidamari、コード Hdmr、リズムの中身、FEEL のずれの数値、キットの値、標準ノート割り当ては、すべて Claude の案です。

## ビルド
GitHub Actions(.github/workflows/build.yml)が windows-latest で自動ビルドします。
完成品は Actions の実行結果の Artifacts「Hidamari-Windows」から取れます。
