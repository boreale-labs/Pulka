<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# テーマ

Pulka はすべての色をテーマから取ります。ライトまたはダークのテーマがあり、その上に **パレット** を重ねます。パレットは、Pulka 独自のもの、同梱のパレットのどれか、または自分のテーマにできます。自分のテーマは、色を書いたファイル、または画像（背景、ロゴ、カバーのないゲームの画像、飾り）も含むフォルダーです。変更は、再起動なしで、すべての画面にすぐ反映されます。

## パレットを選ぶ

*オプション › 外観 › パレット* には、次のものが並びます。

- **デフォルト**：Pulka 独自の色、ネイビーまたはクールホワイト。
- Pulka に同梱のパレット：

  | パレット | テーマ | 見た目 |
  |---|---|---|
  | 風景 | ライトとダーク | Boréale のサイトと同じ、湖の上にオーロラが広がる夜、ライトのテーマではその夜明けが、すべての画面の後ろに広がります。カードからも少し透けて見えます |
  | ハイコントラスト ダーク | ダーク | 黒地に白、黄色で太めのフォーカスリング |
  | ハイコントラスト ライト | ライト | 白地に黒、濃い青で太めのフォーカスリング |
  | オーシャン | ダーク | 深い青に、スカイブルーのアクセント |
  | アメジスト | ライトとダーク | 紫。選んだテーマに従います |
  | サンド | ライト | 温かみのある紙の色に、テラコッタのアクセント |
  | 冬、バレンタインデー、旧正月、春、夏、秋、ハロウィン、クリスマス、大みそか | ライトとダーク | 季節や行事ごとに 1 つずつ：霜と銀、バラ色、赤い漆と金、桜、海と夕焼け、もみじ、紫の夜のかぼちゃ、もみの木と金、真夜中とシャンパン |
  | 季節に合わせて | ライトとダーク | カレンダーに合わせて、その日のもの：10 月 17 日からはハロウィン、12 月はクリスマス、というように。自動で切り替わります。季節や行事が始まる日の午前 0 時、または本体がスリープから戻ったときすぐに、画面がそのパレットに変わります。季節は北半球のものです。正確な日付は Aurore の[テーマのガイド](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons)にあります |

- 自分のテーマ（下記）。その名前で表示されます。

各行には、パレットの色のサンプルが表示されます。背景色に、サーフェスの色の輪を重ね、アクセント色でモチーフ（冬は雪の結晶、ハロウィンはかぼちゃ、オーシャンは波…）を描いたものです。テーマ自身のサムネイルがあるときは、それが表示されます。

季節と行事のパレットには、画面の後ろをゆっくり漂う少数のパーティクルもあります。冬とクリスマスは雪、春は花びら、秋は葉、ハロウィンは残り火、大みそかは紙吹雪、バレンタインデーはハート、旧正月は金色のきらめきです（夏にはありません）。動きが許されているときだけ動きます。*オプション › 外観 › 視覚効果* が *動きを減らす* のとき、または *自動* で本体を手に持っているときは、パーティクルなしでパレットが表示されます。ボタンを押さずに 1 分たつとフェードアウトして止まり、次にボタンを押すと戻ります。

同じ一覧は、*オプション › 外観 › テーマ* の最後と、ヘッダーのテーマボタン（または **−**、続いて *テーマ*）にもあります。1 つのテーマ専用に作られたパレット（オーシャン、サンド、ハイコントラスト）を選ぶと、Pulka もそのテーマに切り替わります。両方のテーマ用のパレットは、*オプション › 外観 › テーマ* に従います。そのあとでもう一方のテーマを選ぶとパレットも変わります。もう一方の対になるパレットがあればそれ（ハイコントラスト ライトとハイコントラスト ダーク）、なければデフォルトに戻ります。テーマの選択画面に、どうなるかが先に表示されます。選択は [`config.json`](../config.md)（`theme_file`）に保存されます。

## 自分のテーマ

テーマは、名前が `.theme` で終わる小さなテキストファイルです。画像があるときは、`theme.theme` という名前のファイルと画像を入れたフォルダーにします（[下記](#テーマフォルダーと画像)）。Pulka のデータフォルダーの `themes` フォルダーに置きます。

- 本体では：`sd:/config/boreale/pulka/themes/`（フォルダーは自分で作ります。Pulka は作りません）。
- デスクトップのシミュレーターでは：`config.json` の隣の `pulka_data/themes/`。

そのあと *オプション › 外観 › パレット* を開き直すと、テーマが `name` で一覧に表示されます。Pulka がまったく読めないファイルは、一覧から外されます。読めない行は飛ばされます。どちらの場合も、何が問題だったか（ファイルと行）がセッションのログ（データフォルダーの `logs/sessions/`）に書かれ、背景の上で文字が読みにくくなるときは警告も出ます。

### いちばん短い例

3 行です。名前、もとにするテーマ、アクセント色。残り（フォーカスリング、スイッチ、ボタン、選択中のタブ）は、文字が読みやすいように Pulka が決めます。

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### ファイルに書けること

```ini
# 一覧に表示される名前
name = Dusk
author = You

# もとにするもの：light、dark、上のパレットのどれか
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light)、またはフォルダー内の別のファイル。省略するとダーク。
inherit = dark

# いくつかの色。ほかの色はすべてここから決まります
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- 色は `#rgb`、`#rrggbb`、`#rrggbbaa`、`rgb(r, g, b)`、`rgba(r, g, b, a)`（`a` は 0 から 1）で書きます。
- `[light]` と `[dark]` のセクションには、一方のテーマだけに適用するものを書きます。両方あるときは、ファイルは *オプション › 外観 › テーマ* に従います。
- `[colors]` では、キーを指定して 1 色ずつ設定します（一覧は [Aurore のテーマのガイド](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)にあります）。たとえば、いちばん控えめな文字の `cadran/text3`、サイドバーの `aurore/sidebar/background` です。
- `counterpart = other.theme`（またはパレット、`builtin:ocean`）は、一方のテーマ専用のファイルで使います。もう一方のテーマ用のファイルで、ライトでもダークでも同じ見た目になります。もう一方のテーマを選ぶと、そちらに切り替わります。
- `icon = moon` は、パレット一覧のその行に表示されるモチーフです。`snowflake`、`heart`、`lantern`、`blossom`、`sun`、`wave`、`leaf`、`pumpkin`、`tree`、`firework`、`gem`、`dune`、`contrast`、`moon`、`bolt`、`sparkle`（初期設定）、またはそのほかの [Aurore のアイコン](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format)のどれかです。
- `background_image = picture.jpg` は、すべての画面の後ろに画像を置きます。画像とそれを使うキーは[下記](#テーマフォルダーと画像)にあります。
- `@include other.inc` は、その位置に、フォルダー内の別のファイルの行を読み込みます（一覧に出ないよう、名前は `.inc` にします）。
- `#` で始まる行はコメントです。あとの行が前の行より優先されます。

### Pulka 独自の色

Aurore のキーに加えて、読み込み画面のダイヤルの色も設定できます。

| キー | 内容 |
|---|---|
| `pulka/dial/line` | 輪と分の目盛り。薄く描かれます |
| `pulka/dial/track` | その日のトラック |
| `pulka/dial/teal` | 光と、その日の弧。薄く描かれます |

読み込み画面は、それ以外はテーマの背景（または背景画像）と文字の色を使います。Pulka のロゴは、テーマが独自のロゴを持ち込まない限り（下記）、自身の色のままです。

### 1 つのファイルに 2 つのテーマ

次の例は、ライトのテーマではライト、ダークのテーマではダークになります。

```ini
name = Forest
author = You

[light]
background = #f1f4ee
surface = #ffffff
text = #1d2a1f
accent = #2f7d4a
pulka/dial/line = #1d2a1f

[dark]
background = #121a14
surface = #1a251c
text = #e6efe7
accent = #6fcf8f
pulka/dial/teal = #6fcf8f
```

## テーマフォルダーと画像

画像があるテーマは、`themes/` の中にそのテーマの名前で作ったフォルダーで、`theme.theme` ファイルと画像（PNG または JPEG。同じ場所か、サブフォルダー内）を入れます。

```
config/boreale/pulka/themes/
├── mint.theme          # 単一のファイル
└── nightfall/          # テーマフォルダー
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

画像は、テーマのファイルからの相対パスで指定し、テーマのフォルダーの中にある必要があります。絶対パス、フォルダーの外に出る `..`、フォルダーの外のファイルへのリンクは拒否され、その行は飛ばされます（どれかはセッションのログに書かれます）。下のキーは、両方のテーマ用に先頭に書くことも、一方のテーマ用に `[light]` または `[dark]` に書くこともできます。`none` は、テーマが継承している画像をなくします。これらのキーがなければ、何も変わりません。

**背景**

| キー | 値 | 内容 |
|---|---|---|
| `background_image` | 画像、または `none` | 読み込み画面を含む、すべての画面の後ろ |
| `background_fit` | `cover`（初期設定）、`contain`、`tile`、`center` | `cover` は画面いっぱいに広げ、端を切り落とします。`contain` は全体を表示します。`tile` は繰り返します。`center` はそのまま中央に置きます |
| `background_dim` | 0 から 1（初期設定は 0.35） | 文字が読めるように、画像の上にテーマの背景色のベールを重ねます。0 は画像そのままです |
| `surface_opacity` | 0 から 1（初期設定は 1） | カード、タイル、チップ、サイドバー、シートが画像の上でどれだけ不透明か。1 未満だと、画像が少し透けます |

細かい画像や明るい画像には、強めのベール（0.5～0.7）が向いています。ベールをかけた画像の上で文字が読みにくくなるときは、セッションのログが警告します。

**ロゴ、アイコン、Pulka の画像**

| キー | 内容 |
|---|---|
| `logo` | ヘッダーと情報画面の Pulka のマークと、読み込み画面のアイコン。四角の枠に合わせて表示されます |
| `icon.<name>` | 画面のアイコンの 1 つ（`settings`、`info`、`gamepad`…：[名前の一覧](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)）。`icon.<name>.tint = true` にすると、白（または黒）の形が、そのときのアイコンの色で描かれます |
| `image.pulka/cover/placeholder` | カバーのないゲームの画像（[Pulka 独自の画像](#pulka-独自の画像)） |
| `preview` | 色のサンプルの代わりに、パレット一覧に表示するテーマのサムネイル：正方形の画像、72 × 72 以上 |

**飾り**

| キー | 内容 |
|---|---|
| `backdrop.header`、`backdrop.sidebar`、`backdrop.dialog` | ヘッダー、サイドバー、ダイアログとシートのパネルの上で、文字の下に置く画像。薄くしてください |
| `decor.top`、`decor.bottom` | 画面の上端または下端に沿った帯で、画面の後ろに置きます（つらら、ガーランド、雪だまり）：透明部分のある PNG で、ヘッダーの最初の 30 単位、またはフッターの最後の 20 単位の範囲内 |
| `<key>_fit`、`<key>_opacity`、`decor.top_height`、`decor.bottom_height` | それぞれが領域をどう埋めるか（`background_fit` と同じ）、不透明度、帯の高さ |
| `particles` | `snow`、`leaves`、`petals`、`embers`、`confetti`、`sparkles`、`hearts`、`bubbles`、または `none` |
| `particles_density` | `low`（初期設定）、`medium`、`high`、または 0 から 1 |
| `particles_color` | カンマ区切りで最大 5 色（初期設定はパレットの色） |
| `particles_speed`、`particles_layer` | 0.25 から 4 倍の速さ。`back`（初期設定：画面の後ろ、カードの間）または `front`（画面の上、より薄く） |

パーティクルには、季節のパレット（上記）と同じ規則が適用されます。動きが許されているときだけ動き、*動きを減らす* のときや、*自動* で本体を手に持っているときは動かず、ボタンを押さずに 1 分たつと止まります。詳しくは、Aurore の[テーマのガイド](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures)を参照してください。

### Pulka 独自の画像

テーマフォルダー（上記）では、Pulka の次の画像を置き換えられます（`image.<key> = file.png`。テーマのフォルダー内、PNG または JPEG）。

| キー | 内容 | ないとき |
|---|---|---|
| `pulka/cover/placeholder` | カバーのないゲームの表示。ライブラリ、カタログ、ホームのタブ、ダウンロード、そのゲームのページで使われます。画像はカバーの四角に合わせて広がり（端は切り落とされ、中央に置かれ、角は丸められます）、最大 512 × 512 にします | カバーの下地にゲームパッド |

テーマの `logo` は、ヘッダーと情報画面の Pulka のマークと、読み込み画面のアイコン（同じ光の上）の代わりになります。

### 例：Nightfall

月明かりの夜空を、夜と夜明けで描いた完全なテーマフォルダーが、Pulka のリポジトリにあります：[`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall)。画像は `tools/make_example_theme.py` で描かれ、それぞれ数十 KB です。

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # 背景（夜と夜明け）
├── logo-dark.png, logo-light.png  # ロゴ、256 × 256
├── cover.png                      # カバーのないゲーム、512 × 512
├── preview.png                    # パレット一覧のサムネイル、128 × 128
└── stars-night.png, stars-day.png # ダイアログの薄い模様（タイル表示）
```

```ini
# Nightfall：docs/themes.md の例のテーマフォルダー。画像は
# tools/make_example_theme.py で描かれます。フォルダーごと SD カードの
# config/boreale/pulka/themes/ にコピーしてください。
name = Nightfall
author = Pulka
version = 1.0
description = A moonlit sky behind every screen, at night or at dawn.
icon = moon

# 選択画面のサムネイルと、カバーのないゲームの画像
preview = preview.png
image.pulka/cover/placeholder = cover.png

# すべての画面の後ろ：画像がウィンドウを埋め、カードから少し透けます
background_fit = cover
surface_opacity = 0.88

# ダイアログに星の薄い模様と、漂う少しのきらめき
# （オプション › 外観 › 視覚効果 が「動きを減らす」のときは出ません）
backdrop.dialog_fit = tile
backdrop.dialog_opacity = 0.45
particles = sparkles
particles_density = low

[light]
background = #f4f0fa
surface = #ffffff
text = #241f38
accent = #5c4cbe
background_image = day.jpg
background_dim = 0.5
logo = logo-light.png
backdrop.dialog = stars-day.png

[dark]
background = #0e1430
surface = #182042
text = #eef0ff
accent = #8e9cff
background_image = night.jpg
background_dim = 0.3
logo = logo-dark.png
backdrop.dialog = stars-night.png
```

インストールするには、`nightfall` フォルダーごと SD カードの `config/boreale/pulka/themes/` にコピーし（`sd:/config/boreale/pulka/themes/nightfall/theme.theme`）、*オプション › 外観 › パレット* で *Nightfall* を選びます。両方のテーマに対応しているので、*オプション › 外観 › テーマ* で夜か夜明けかを選べます。自分のテーマを作り始めるには、別のフォルダー名でコピーし、`name` を変更して、画像を差し替えます。

## うまくいかないとき

- パレットが一覧に出ない：ファイルが `.theme` で終わり、SD カードの `config/boreale/pulka/themes/` にあることを確認してください。Pulka が読めなかったものは、セッションのログに書かれています。
- テーマフォルダーが一覧に出ない：ファイルの名前はフォルダー直下の `theme.theme` である必要があります。指定した画像がないときも、一覧から外されます（どれかはログに書かれます）。
- 画像が表示されない：PNG または JPEG（WebP は不可）で、テーマのフォルダー内にあり、書かれたとおりの名前（大文字小文字も含む）である必要があります。
- パーティクルが出ない：動くのは、*オプション › 外観 › 視覚効果* が *常にすべて* のとき、または *自動* でテレビに接続しているときだけで、ボタンを押さずに 1 分たつと止まります。
- 文字が読みにくい：ログに、どの色がどの背景の上で、どれだけ読みにくいかが書かれています。2 色のどちらかを変更してください。
- Pulka 独自の色に戻すには：*オプション › 外観 › パレット › デフォルト*。
