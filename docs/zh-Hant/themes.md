<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# 主題

Pulka 的每一種顏色都來自它的主題：淺色或深色主題，再在上面套用**配色**。配色可以是 Pulka 自己的、隨附的配色之一，或是你自己的主題：一個顏色檔案，或是一個還包含圖片（背景、標誌、沒有封面的遊戲的圖片、裝飾）的資料夾。變更會立即顯示在每個畫面上，不需要重新啟動。

## 選擇配色

*偏好設定 › 外觀 › 配色*會列出：

- **預設**：Pulka 自己的顏色，海軍藍或冷白色。
- Pulka 隨附的配色：

  | 配色 | 主題 | 看起來如何 |
  |---|---|---|
  | 風景 | 淺色和深色 | 與 Boréale 網站相同的風景鋪在每個畫面後方：湖上極光之夜，淺色主題下則是它的黎明；卡片會微微透出它 |
  | 高對比深色 | 深色 | 黑底白字，黃色的焦點框，較粗 |
  | 高對比淺色 | 淺色 | 白底黑字，深藍色的焦點框，較粗 |
  | 海洋 | 深色 | 深藍色，天藍色的強調色 |
  | 紫水晶 | 淺色和深色 | 紫羅蘭色，隨所選的主題而變 |
  | 沙色 | 淺色 | 溫暖的紙張色，赤陶色的強調色 |
  | 冬季、情人節、農曆新年、春季、夏季、秋季、萬聖節、聖誕節、跨年夜 | 淺色和深色 | 每個季節和節日各一套：霜與銀、玫瑰、紅漆與金、櫻花、海與夕陽、楓葉、紫色夜晚中的南瓜、松樹與金、午夜與香檳 |
  | 隨季節變化 | 淺色和深色 | 依日曆決定當天的那一套：10 月 17 日起是萬聖節，12 月是聖誕節，依此類推。它會自己變換：季節或節日開始的那天，畫面會在午夜，或主機一喚醒時，換成它的配色。季節以北半球為準；Aurore 的[主題指南](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons)有確切的日期 |

- 你自己的主題（見下文），以它們的名稱顯示。

每一行都會顯示配色的色票：以它的表面色為圓環的背景，以它的強調色呈現圖案（冬季是雪花，萬聖節是南瓜，海洋是波浪…），或是主題自己的縮圖（如果有的話）。

季節和節日的背後，畫面後方還有一些輕輕飄動的粒子：冬季和聖誕節是雪，春季是花瓣，秋季是落葉，萬聖節是餘燼，跨年夜是彩紙，情人節是愛心，農曆新年是金色的閃光（夏季沒有）。它們只在允許動態時才會移動：*偏好設定 › 外觀 › 視覺效果*設為*減少動態效果*，或設為*自動：電視上完整*且主機在手持時，配色會在沒有它們的情況下顯示。一分鐘沒有按任何按鈕後，它們會淡出並停止，下次按鈕時再回來。

同一份清單也在*偏好設定 › 外觀 › 主題*的末尾，以及標題列的主題按鈕中（或按 **−**，再選*主題*）。只為一種主題設計的配色（海洋、沙色、高對比的兩套）也會把 Pulka 切換到該主題；為兩種主題設計的，則跟隨*偏好設定 › 外觀 › 主題*。之後選擇另一種主題，配色也會跟著改變：有另一半時換成它的另一半（高對比淺色和高對比深色），否則回到預設；主題選擇器會事先顯示會是哪一種。你的選擇保存在 [`config.json`](../config.md)（`theme_file`）中。

## 你自己的主題

主題是一個小型文字檔，檔名以 `.theme` 結尾；如果它有圖片，則是一個資料夾，裡面放著名為 `theme.theme` 的檔案和它的圖片（[見下文](#主題資料夾與圖片)）。把它放進 Pulka 資料夾的 `themes` 資料夾：

- 在主機上：`sd:/config/boreale/pulka/themes/`（請自己建立這個資料夾：Pulka 不會建立）；
- 在桌面模擬器中：`pulka_data/themes/`，位於 `config.json` 旁邊。

然後重新開啟*偏好設定 › 外觀 › 配色*：主題會以它的 `name` 列出。Pulka 完全無法讀取的檔案會被排除在清單之外；無法讀取的一行會被略過。無論哪一種，出錯的地方（檔案和行）都會寫入工作階段的記錄（資料資料夾中的 `logs/sessions/`），當某段文字在它的背景上很難閱讀時，還會附上警告。

### 最簡單的

三行：名稱、它的起點主題，以及一個強調色。Pulka 會算出其餘的一切（焦點框、開關、按鈕、選取的分頁），並保持文字清晰可讀。

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### 檔案可以設定的內容

```ini
# 顯示在清單中
name = Dusk
author = 你

# 它的起點：light、dark、上面的配色之一
# (builtin:ocean、builtin:sand、builtin:amethyst、builtin:high-contrast-dark、
# builtin:high-contrast-light) 或資料夾中的另一個檔案。沒有的話是深色。
inherit = dark

# 幾種顏色，其他所有顏色都由它們推算出來
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- 顏色可以寫成 `#rgb`、`#rrggbb`、`#rrggbbaa`、`rgb(r, g, b)` 或 `rgba(r, g, b, a)`（`a` 從 0 到 1）。
- `[light]` 和 `[dark]` 區段放只屬於某一種主題的內容：兩者都有時，檔案會跟隨*偏好設定 › 外觀 › 主題*。
- `[colors]` 以任何單一顏色的鍵來設定它（清單在 [Aurore 的主題指南](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)中），例如最淡的文字 `cadran/text3`，或側邊欄的 `aurore/sidebar/background`。
- `counterpart = other.theme`（或一個配色，`builtin:ocean`），用在只為一種主題設計的檔案中：它指向搭配另一種主題的檔案，在淺色或深色下呈現相同的外觀。選擇另一種主題時會切換到它。
- `icon = moon` 是它在配色清單中那一行顯示的圖案：`snowflake`、`heart`、`lantern`、`blossom`、`sun`、`wave`、`leaf`、`pumpkin`、`tree`、`firework`、`gem`、`dune`、`contrast`、`moon`、`bolt`、`sparkle`（預設），或 [Aurore 的圖示](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format)中的任何其他一個。
- `background_image = picture.jpg` 會在每個畫面後方放一張圖片；圖片和使用它們的鍵[見下文](#主題資料夾與圖片)。
- `@include other.inc` 會在該處讀入資料夾中另一個檔案的各行（請把它命名為 `.inc`，這樣它就不會被列出）。
- 以 `#` 開頭的行是註解；後面的行優先於前面的行。

### Pulka 自己的顏色

除了 Aurore 的鍵之外，檔案還可以設定載入畫面上刻度盤的顏色：

| 鍵 | 用途 |
|---|---|
| `pulka/dial/line` | 它的圓環和分鐘刻度，繪製得很淡 |
| `pulka/dial/track` | 一天的軌跡 |
| `pulka/dial/teal` | 它的光暈和一天的弧線，很淡 |

載入畫面其餘部分則採用主題的背景（或它的背景圖片）和文字。Pulka 的標誌保持它自己的顏色，除非主題帶有自己的標誌（見下文）。

### 一個檔案兩種主題

這個在淺色主題下是淺色，在深色主題下是深色：

```ini
name = Forest
author = 你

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

## 主題資料夾與圖片

帶有圖片的主題是 `themes/` 中的一個資料夾，以主題命名，裡面放著它的檔案 `theme.theme` 和它的圖片（PNG 或 JPEG），可以在旁邊，也可以在子資料夾中：

```
config/boreale/pulka/themes/
├── mint.theme          # 單一檔案
└── nightfall/          # 主題資料夾
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

圖片的名稱是相對於主題檔案的，而且必須留在主題的資料夾內：絕對路徑、跳出資料夾的 `..`，或指向資料夾外檔案的連結都會被拒絕，那一行會被略過（工作階段的記錄會說明是哪一行）。下面的每個鍵可以寫在最上方（適用於兩種主題），也可以寫在 `[light]` 或 `[dark]` 中（只適用於一種）；`none` 會去掉主題繼承來的圖片。沒有這些鍵時，什麼都不會改變。

**背景**

| 鍵 | 值 | 用途 |
|---|---|---|
| `background_image` | 一張圖片，或 `none` | 在每個畫面後方，包括載入畫面 |
| `background_fit` | `cover`（預設）、`contain`、`tile`、`center` | `cover` 填滿畫面，邊緣被裁切；`contain` 完整顯示；`tile` 重複排列；`center` 以原樣放在中間 |
| `background_dim` | 0 到 1（預設 0.35） | 在圖片上覆蓋一層主題背景色的薄紗，讓文字清晰可讀：0 則原樣顯示圖片 |
| `surface_opacity` | 0 到 1（預設 1） | 卡片、磁貼、標籤、側邊欄和資料頁在圖片之上的不透明度：小於 1 時，圖片會稍微透出來 |

雜亂或明亮的圖片需要更強的薄紗（0.5 到 0.7）。當文字在圖片及其薄紗之上會難以閱讀時，工作階段的記錄會發出警告。

**標誌、圖示和 Pulka 的圖片**

| 鍵 | 用途 |
|---|---|
| `logo` | Pulka 在標題列和「關於」中的標記，以及它在載入畫面上的圖示，放進它們的方形中 |
| `icon.<name>` | 畫面圖示之一（`settings`、`info`、`gamepad`…：[名稱](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)）；`icon.<name>.tint = true` 會以圖示當下的顏色，繪製成白色（或黑色）的形狀 |
| `image.pulka/cover/placeholder` | 沒有封面的遊戲的圖片（[Pulka 自己的圖片](#pulka-自己的圖片)） |
| `preview` | 主題在配色清單中的縮圖，取代它的色票：一張方形圖片，至少 72 × 72 |

**裝飾**

| 鍵 | 用途 |
|---|---|
| `backdrop.header`、`backdrop.sidebar`、`backdrop.dialog` | 在標題列、側邊欄，或對話框和資料頁的面板之上、文字之下的一張圖片：請保持淡雅 |
| `decor.top`、`decor.bottom` | 沿畫面頂端或底端邊緣的一條帶狀圖片，位於畫面後方（冰柱、花環、雪堆）：一個帶透明度的 PNG，位於標題列的前 30 單位或頁尾的最後 20 單位內 |
| `<key>_fit`、`<key>_opacity`、`decor.top_height`、`decor.bottom_height` | 每一個如何填滿它的區域（同 `background_fit`）、它的不透明度、帶狀圖片的高度 |
| `particles` | `snow`、`leaves`、`petals`、`embers`、`confetti`、`sparkles`、`hearts`、`bubbles`，或 `none` |
| `particles_density` | `low`（預設）、`medium`、`high`，或 0 到 1 |
| `particles_color` | 最多五種顏色，以逗號分隔（預設取自配色） |
| `particles_speed`、`particles_layer` | 0.25 到 4 倍速；`back`（預設：在畫面後方、卡片之間）或 `front`（在它們之上，較淡） |

粒子遵循與季節配色相同的規則（見上文）：它們只在允許動態時才會移動，*減少動態效果*時或*自動*模式下手持時絕不會動，並在一分鐘沒有按任何按鈕後停止。Aurore 的[主題指南](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures)有每個細節。

### Pulka 自己的圖片

主題資料夾（見上文）可以取代 Pulka 的這些圖片（`image.<key> = file.png`，位於主題的資料夾中，PNG 或 JPEG）：

| 鍵 | 用途 | 沒有它時 |
|---|---|---|
| `pulka/cover/placeholder` | 沒有封面的遊戲所顯示的內容，在遊戲庫、目錄、首頁分頁、下載和它的頁面中：圖片會填滿封面的方形（邊緣被裁切、置中、圓角）；最大 512 × 512 | 封面底座上的一個遊戲手把 |

主題的 `logo` 會取代 Pulka 在標題列和「關於」中的標記，以及它在載入畫面上的圖示（在同一個光暈之上）。

### 範例：Nightfall

一個完整的主題資料夾，月光照耀的夜空與黎明，放在 Pulka 的儲存庫中：[`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall)。它的圖片由 `tools/make_example_theme.py` 繪製，每張只有幾十 KB：

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # 背景，夜晚和黎明
├── logo-dark.png, logo-light.png  # 標誌，256 × 256
├── cover.png                      # 沒有封面的遊戲，512 × 512
├── preview.png                    # 它在配色清單中的縮圖，128 × 128
└── stars-night.png, stars-day.png # 對話框的淡淡圖案，平鋪
```

```ini
# Nightfall: the example theme folder of docs/themes.md. Its pictures are
# drawn by tools/make_example_theme.py. Copy the whole folder into
# config/boreale/pulka/themes/ on the SD card.
name = Nightfall
author = Pulka
version = 1.0
description = A moonlit sky behind every screen, at night or at dawn.
icon = moon

# The picker's thumbnail, and the picture of a game without a cover
preview = preview.png
image.pulka/cover/placeholder = cover.png

# Behind every screen: the picture fills the window, the cards let it show a little
background_fit = cover
surface_opacity = 0.88

# A faint pattern of stars on the dialogs, and a few sparkles drifting
# (never with Preferences › Visual effects at Reduced motion)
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

安裝方式：把整個 `nightfall` 資料夾複製到 SD 卡上的 `config/boreale/pulka/themes/`（`sd:/config/boreale/pulka/themes/nightfall/theme.theme`），然後在*偏好設定 › 外觀 › 配色*中選擇 *Nightfall*。它兩種主題都有：*偏好設定 › 外觀 › 主題*可以選擇夜晚或黎明。要開始製作你自己的主題，請用另一個資料夾名稱複製它，修改它的 `name`，並替換圖片。

## 如果看起來不對

- 配色沒有列出：請檢查檔案是否以 `.theme` 結尾、是否位於 SD 卡上的 `config/boreale/pulka/themes/`，並查看工作階段的記錄，了解 Pulka 無法讀取的內容。
- 主題資料夾沒有列出：它的檔案必須命名為 `theme.theme`，直接放在資料夾內；它指名的某張圖片不存在時，也會讓它被排除（記錄會說明是哪一張）。
- 圖片沒有顯示：它必須是 PNG 或 JPEG（不是 WebP），位於主題的資料夾內，並與寫下的名稱完全一致（包括大小寫）。
- 沒有粒子：它們只在*偏好設定 › 外觀 › 視覺效果*設為*始終完整*，或設為*自動：電視上完整*且在電視上時才會移動，並在一分鐘沒有按任何按鈕後暫停。
- 文字難以閱讀：記錄會說明是哪個顏色在哪個背景上，以及差多少；請修改兩者之一。
- 要回到 Pulka 自己的顏色：*偏好設定 › 外觀 › 配色 › 預設*。
