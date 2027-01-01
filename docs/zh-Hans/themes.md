<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# 主题

Pulka 的所有颜色都取自它的主题：先是浅色或深色主题，再在上面叠加一套**配色**。配色可以是 Pulka 自己的、随它附带的某一套，或者是你自己的主题：一个颜色文件，或者一个同时带有图片（背景、标志、没有封面的游戏的图片、装饰）的文件夹。更改会立即在所有画面上生效，无需重新启动。

## 选择配色

*偏好设置 › 外观 › 配色*列出：

- **默认**：Pulka 自己的颜色，海军蓝或冷白色。
- 随 Pulka 附带的配色：

  | 配色 | 主题 | 外观 |
  |---|---|---|
  | 风景 | 浅色和深色 | 与 Boréale 网站相同的风景铺在每个画面后面：湖上极光之夜，浅色主题下则是它的黎明；卡片会微微透出它 |
  | 高对比度深色 | 深色 | 黑底白字，黄色的焦点框，更粗 |
  | 高对比度浅色 | 浅色 | 白底黑字，深蓝色的焦点框，更粗 |
  | 海洋 | 深色 | 深蓝色，天蓝色的强调色 |
  | 紫水晶 | 浅色和深色 | 紫罗兰色，随所选主题变化 |
  | 沙色 | 浅色 | 暖色的纸张，陶土色的强调色 |
  | 冬季、情人节、农历新年、春季、夏季、秋季、万圣节、圣诞节、跨年夜 | 浅色和深色 | 每个季节和节日各一套：冰霜与银色、玫瑰、红漆与金色、樱花、大海与日落、枫叶、紫色夜晚中的南瓜、松树与金色、午夜与香槟 |
  | 随季节变化 | 浅色和深色 | 按日历取当天适用的那一套：10 月 17 日起是万圣节，12 月是圣诞节，依此类推。它会自行切换：在一个季节或节日开始的那天，各个画面会在午夜，或主机一醒来，就采用它的配色。季节以北半球为准；Aurore 的[主题指南](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons)（英文）列出了确切的日期 |

- 你自己的主题（见下文），以它们的名称显示。

每一行都显示这套配色的颜色色板：它的背景，其表面色作为圆环，其图案采用它的强调色（冬季是雪花，万圣节是南瓜，海洋是波浪…）；如果主题自带缩略图，则显示缩略图。

季节和节日还有一些粒子，在画面后面轻轻飘动：冬季和圣诞节是雪，春季是花瓣，秋季是树叶，万圣节是余烬，跨年夜是彩纸，情人节是爱心，农历新年是金色的火花（夏季没有）。它们只在允许动态效果时才会移动：当*偏好设置 › 外观 › 视觉效果*为*减少动态效果*，或为*自动*而主机在手持状态时，配色会不带粒子显示。一分钟内没有按任何按键，它们会淡出并停下，下一次按键时再回来。

同一份列表也在*偏好设置 › 外观 › 主题*的末尾，以及标题栏的主题按钮中（或按 **−**，然后选择*主题*）。只为一个主题制作的配色（海洋、沙色、高对比度的两套）也会让 Pulka 切换到那个主题；为两个主题制作的配色则随*偏好设置 › 外观 › 主题*变化。之后选择另一个主题时，配色也会随之改变：如果有对应的另一半，就换成它（高对比度浅色和高对比度深色），否则回到“默认”；主题选择器会事先说明是哪一种。这个选择保存在 [`config.json`](../config.md)（`theme_file`）中。

## 你自己的主题

主题是一个名称以 `.theme` 结尾的小文本文件；如果带有图片，则是一个文件夹，里面有它的文件（名为 `theme.theme`）和它的图片（[见下文](#主题文件夹和图片)）。把它放进 Pulka 数据文件夹的 `themes` 文件夹：

- 在主机上：`sd:/config/boreale/pulka/themes/`（请自己创建这个文件夹：Pulka 不会创建）；
- 在桌面模拟器中：`pulka_data/themes/`，与 `config.json` 放在一起。

然后重新打开*偏好设置 › 外观 › 配色*：主题会以它的 `name` 出现在列表中。Pulka 完全无法读取的文件会被排除在列表之外；无法读取的行会被跳过。无论哪种情况，出错的地方（文件和行）都会写入本次运行的日志（数据文件夹中的 `logs/sessions/`），当某段文字在它的背景上难以阅读时，还会附上警告。

### 最短的主题

三行：名称、它所基于的主题，以及一个强调色。其余的 Pulka 会自己推算（焦点框、开关、按钮、选中的标签页），并保证文字清晰可读。

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### 文件里可以写什么

```ini
# 显示在列表中
name = Dusk
author = You

# 它基于什么：light、dark、上面的某一套配色
# （builtin:ocean、builtin:sand、builtin:amethyst、builtin:high-contrast-dark、
# builtin:high-contrast-light），或文件夹中的另一个文件。省略时为 dark。
inherit = dark

# 少数几个颜色，其他所有颜色都由它们推算而来
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- 颜色可以写成 `#rgb`、`#rrggbb`、`#rrggbbaa`、`rgb(r, g, b)` 或 `rgba(r, g, b, a)`（`a` 为 0 到 1）。
- `[light]` 和 `[dark]` 段落存放只属于某一个主题的内容：两者都有时，文件会随*偏好设置 › 外观 › 主题*变化。
- `[colors]` 按键设置任意单个颜色（键的列表见 [Aurore 的主题指南](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)），例如 `cadran/text3` 表示最淡的文字，`aurore/sidebar/background` 表示侧栏。
- `counterpart = other.theme`（或某套配色，如 `builtin:ocean`），用在只为一个主题制作的文件中：指向另一个主题对应的文件，在浅色或深色下呈现同样的外观。选择另一个主题时会切换到它。
- `icon = moon` 是它的那一行在配色列表中显示的图案：`snowflake`、`heart`、`lantern`、`blossom`、`sun`、`wave`、`leaf`、`pumpkin`、`tree`、`firework`、`gem`、`dune`、`contrast`、`moon`、`bolt`、`sparkle`（默认），或 [Aurore 的图标](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format)中的任何其他图案。
- `background_image = picture.jpg` 在每个画面后面放一张图片；图片和使用它们的键见[下文](#主题文件夹和图片)。
- `@include other.inc` 会在该位置读入文件夹中另一个文件的各行（把它命名为 `.inc`，这样它就不会出现在列表中）。
- 以 `#` 开头的行是注释；后面的行覆盖前面的行。

### Pulka 自己的颜色

除了 Aurore 的键之外，文件还可以设置加载画面上表盘的颜色：

| 键 | 作用 |
|---|---|
| `pulka/dial/line` | 它的圆环和分钟刻度，绘制得很淡 |
| `pulka/dial/track` | 一天的轨道 |
| `pulka/dial/teal` | 它的光晕和一天的弧线，很淡 |

加载画面的其余部分采用主题的背景（或它的背景图片）和文字。Pulka 的标志保持它自己的颜色，除非主题带来了自己的标志（见下文）。

### 一个文件中的两个主题

这个主题在浅色主题下是浅色，在深色主题下是深色：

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

## 主题文件夹和图片

带图片的主题是 `themes/` 中的一个文件夹，以主题命名，里面有它的文件 `theme.theme` 和它的图片（PNG 或 JPEG），放在它旁边或子文件夹中：

```
config/boreale/pulka/themes/
├── mint.theme          # 单个文件
└── nightfall/          # 主题文件夹
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

图片的名称相对于主题文件来写，并且必须位于主题的文件夹之内：绝对路径、跳出文件夹的 `..`，或指向文件夹之外文件的链接都会被拒绝，该行会被跳过（本次运行的日志会说明是哪一行）。下面的每个键都可以写在最上面（对两个主题都生效），或写在 `[light]` 或 `[dark]` 中（只对一个主题生效）；`none` 会去掉主题所继承的图片。没有这些键时，一切照旧。

**背景**

| 键 | 值 | 作用 |
|---|---|---|
| `background_image` | 一张图片，或 `none` | 在每个画面后面，包括加载画面 |
| `background_fit` | `cover`（默认）、`contain`、`tile`、`center` | `cover` 铺满屏幕，边缘被裁掉；`contain` 完整显示；`tile` 平铺；`center` 按原样居中放置 |
| `background_dim` | 0 到 1（默认 0.35） | 在图片上叠一层主题背景色的薄纱，让文字清晰可读：0 表示按原样显示图片 |
| `surface_opacity` | 0 到 1（默认 1） | 卡片、方块、标签、侧栏和面板在图片之上的不透明程度：低于 1 时，图片会从它们后面稍微透出来 |

内容杂乱或很亮的图片需要更浓的薄纱（0.5 到 0.7）。当文字在图片及其薄纱之上难以阅读时，本次运行的日志会发出警告。

**标志、图标和 Pulka 的图片**

| 键 | 作用 |
|---|---|
| `logo` | Pulka 在标题栏和“关于”中的标记，以及它在加载画面上的图标，适配到它们的方框中 |
| `icon.<name>` | 各个画面的图标之一（`settings`、`info`、`gamepad`…：[名称列表](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)）；`icon.<name>.tint = true` 会绘制白色（或黑色）的形状，并采用图标当前的颜色 |
| `image.pulka/cover/placeholder` | 没有封面的游戏的图片（[Pulka 自带的图片](#pulka-自带的图片)） |
| `preview` | 主题在配色列表中的缩略图，取代它的颜色色板：一张方形图片，至少 72 × 72 |

**装饰**

| 键 | 作用 |
|---|---|
| `backdrop.header`、`backdrop.sidebar`、`backdrop.dialog` | 铺在标题栏、侧栏或对话框与面板之上的图片，位于它们的文字之下：请保持很淡 |
| `decor.top`、`decor.bottom` | 沿屏幕顶部或底部边缘的一条图带，位于各个画面后面（冰柱、花环、雪堆）：带透明度的 PNG，限制在标题栏最初的 30 个单位或页脚最后的 20 个单位之内 |
| `<key>_fit`、`<key>_opacity`、`decor.top_height`、`decor.bottom_height` | 每一项如何填满它的区域（同 `background_fit`）、它的不透明度、图带的高度 |
| `particles` | `snow`、`leaves`、`petals`、`embers`、`confetti`、`sparkles`、`hearts`、`bubbles`，或 `none` |
| `particles_density` | `low`（默认）、`medium`、`high`，或 0 到 1 |
| `particles_color` | 最多五种颜色，以逗号分隔（默认取自配色） |
| `particles_speed`、`particles_layer` | 0.25 到 4 倍速；`back`（默认：在画面后面、卡片之间）或 `front`（在它们之上，更淡） |

粒子遵循与季节配色相同的规则（见上文）：它们只在允许动态效果时才会移动，在*减少动态效果*下，或在*自动*下手持时都不会动，并在一分钟没有按任何按键后停下。Aurore 的[主题指南](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures)有每一个细节。

### Pulka 自带的图片

主题文件夹（见上文）可以替换 Pulka 的这些图片（`image.<key> = file.png`，位于主题的文件夹中，PNG 或 JPEG）：

| 键 | 作用 | 没有它时 |
|---|---|---|
| `pulka/cover/placeholder` | 没有封面的游戏在游戏库、目录、主页标签页、下载和它的页面中显示的内容：图片填满封面的方框（边缘被裁掉，居中，圆角）；最大 512 × 512 | 封面底板上的一个游戏手柄 |

主题的 `logo` 取代 Pulka 在标题栏和“关于”中的标记，以及它在加载画面上的图标（在同样的光晕之上）。

### 一个示例：Nightfall

Pulka 的仓库中有一个完整的主题文件夹，一片月光下的夜空和黎明：[`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall)。它的图片由 `tools/make_example_theme.py` 绘制，每张几十 KB：

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # 背景，夜晚和黎明
├── logo-dark.png, logo-light.png  # 标志，256 × 256
├── cover.png                      # 没有封面的游戏，512 × 512
├── preview.png                    # 它在配色列表中的缩略图，128 × 128
└── stars-night.png, stars-day.png # 对话框上淡淡的图案，平铺
```

```ini
# Nightfall：docs/themes.md 的示例主题文件夹。它的图片由
# tools/make_example_theme.py 绘制。把整个文件夹复制到 SD 卡上的
# config/boreale/pulka/themes/ 中。
name = Nightfall
author = Pulka
version = 1.0
description = A moonlit sky behind every screen, at night or at dawn.
icon = moon

# 选择器中的缩略图，以及没有封面的游戏的图片
preview = preview.png
image.pulka/cover/placeholder = cover.png

# 每个画面后面：图片填满窗口，卡片让它稍微透出来
background_fit = cover
surface_opacity = 0.88

# 对话框上淡淡的星星图案，以及几点轻轻飘动的火花
# （*偏好设置 › 外观 › 视觉效果*为“减少动态效果”时绝不会动）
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

安装方法：把整个 `nightfall` 文件夹复制到 SD 卡的 `config/boreale/pulka/themes/` 中（`sd:/config/boreale/pulka/themes/nightfall/theme.theme`），然后在*偏好设置 › 外观 › 配色*中选择 *Nightfall*。它同时支持两个主题：*偏好设置 › 外观 › 主题*决定显示夜晚还是黎明。要做一个你自己的主题，请把它复制到另一个文件夹名下，修改它的 `name`，并替换图片。

## 如果看起来不对

- 配色没有出现在列表中：检查文件是否以 `.theme` 结尾、是否位于 SD 卡的 `config/boreale/pulka/themes/` 中，并查看本次运行的日志，了解 Pulka 哪里读不了。
- 主题文件夹没有出现在列表中：它的文件必须命名为 `theme.theme`，直接位于文件夹里面；它所指的图片如果不存在，也会让它被排除（日志会说明是哪一张）。
- 图片没有显示：必须是 PNG 或 JPEG（不是 WebP），位于主题的文件夹之内，并且名称与所写的完全一致（包括字母的大小写）。
- 没有粒子：只有在*偏好设置 › 外观 › 视觉效果*为*始终完整*，或为*自动*且在电视上时，它们才会移动，并在一分钟没有按任何按键后暂停。
- 文字难以阅读：日志会说明是哪个颜色在哪个背景上、差多少；改变这两者之一即可。
- 回到 Pulka 自己的颜色：*偏好设置 › 外观 › 配色 › 默认*。
