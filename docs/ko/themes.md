<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# 테마

Pulka는 모든 색을 테마에서 가져옵니다. 라이트 또는 다크 테마가 있고, 그 위에 **팔레트**가 올라갑니다. 팔레트는 Pulka 자체의 것, 함께 제공되는 팔레트 중 하나, 또는 직접 만든 테마(색을 담은 파일, 또는 이미지(배경, 로고, 커버가 없는 게임의 이미지, 장식)까지 담은 폴더)일 수 있습니다. 바꾸면 다시 시작하지 않아도 모든 화면에 바로 반영됩니다.

## 팔레트 고르기

*환경 설정 › 외관 › 팔레트*에는 다음이 나열됩니다.

- **기본값**: Pulka 자체의 색, 네이비 또는 차가운 흰색.
- Pulka와 함께 제공되는 팔레트:

  | 팔레트 | 테마 | 모습 |
  |---|---|---|
  | 풍경 | 라이트와 다크 | Boréale 웹사이트처럼 호수 위에 오로라가 뜬 밤, 라이트 테마에서는 그 새벽이 모든 화면 뒤에 펼쳐집니다. 카드 너머로도 조금 비칩니다 |
  | High contrast dark | 다크 | 검은 바탕에 흰색, 노란 포커스 링, 더 굵게 |
  | High contrast light | 라이트 | 흰 바탕에 검은색, 짙은 파란 포커스 링, 더 굵게 |
  | Ocean | 다크 | 짙은 파랑, 하늘색 강조색 |
  | Amethyst | 라이트와 다크 | 보라, 선택한 테마를 따름 |
  | Sand | 라이트 | 따뜻한 종이, 테라코타 강조색 |
  | Winter, Valentine's Day, Lunar New Year, Spring, Summer, Autumn, Halloween, Christmas, New Year's Eve | 라이트와 다크 | 계절과 명절마다 하나씩: 서리와 은색, 장미색, 붉은 칠기와 금색, 벚꽃, 바다와 석양, 단풍, 보라색 밤의 호박, 소나무와 금색, 자정과 샴페인 |
  | Seasonal | 라이트와 다크 | 달력에 따라 그날에 맞는 것: 10월 17일부터 Halloween, 12월에는 Christmas 등. 저절로 바뀝니다. 계절이나 명절이 시작되는 날, 자정에 또는 본체가 깨어나는 즉시 화면이 그 팔레트로 바뀝니다. 계절은 북반구 기준이며, 정확한 날짜는 Aurore의 [테마 가이드](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons)에 있습니다 |

- 직접 만든 테마(아래), 그 이름으로.

각 줄에는 팔레트 색의 견본이 표시됩니다. 표면색이 고리로 둘러싼 배경, 그리고 강조색의 모티프(Winter는 눈송이, Halloween은 호박, Ocean은 물결…)이며, 테마에 자체 썸네일이 있으면 그것이 표시됩니다.

계절과 명절 팔레트에는 화면 뒤에서 은은하게 떠다니는 입자도 있습니다. Winter와 Christmas는 눈, Spring은 꽃잎, Autumn은 낙엽, Halloween은 불씨, New Year's Eve는 색종이, Valentine's Day는 하트, Lunar New Year는 금빛 반짝임입니다(Summer는 없음). 움직임이 허용될 때만 움직입니다. *환경 설정 › 외관 › 시각 효과*가 *움직임 줄이기*이거나, *자동*인데 본체를 손에 들고 있으면 팔레트는 입자 없이 표시됩니다. 버튼을 누르지 않은 채 1분이 지나면 입자는 사라지고 멈추며, 다음에 버튼을 누르면 돌아옵니다.

같은 목록이 *환경 설정 › 외관 › 테마*의 끝과 헤더의 테마 버튼(또는 **−**, 그다음 *테마*)에도 있습니다. 한 테마용으로만 만든 팔레트(Ocean, Sand, 고대비 팔레트)를 고르면 Pulka도 그 테마로 바뀌고, 둘 다를 위한 팔레트는 *환경 설정 › 외관 › 테마*를 따릅니다. 이후 다른 테마를 고르면 팔레트도 바뀝니다. 다른 한쪽이 있으면 그쪽으로(High contrast light와 High contrast dark), 없으면 기본값으로 돌아가며, 테마 선택 화면이 미리 어느 쪽인지 알려 줍니다. 선택은 [`config.json`](../config.md)(`theme_file`)에 보관됩니다.

## 직접 만드는 테마

테마는 이름이 `.theme`로 끝나는 작은 텍스트 파일이거나, 이미지가 있으면 `theme.theme`라는 파일과 이미지를 담은 폴더입니다([아래](#테마-폴더와-이미지)). Pulka 데이터 폴더의 `themes` 폴더에 넣습니다.

- 본체에서: `sd:/config/boreale/pulka/themes/`(폴더는 직접 만드세요. Pulka가 만들지 않습니다).
- 데스크톱 시뮬레이터에서: `config.json` 옆의 `pulka_data/themes/`.

그런 다음 *환경 설정 › 외관 › 팔레트*를 다시 열면 테마가 `name`으로 나열됩니다. Pulka가 전혀 읽을 수 없는 파일은 목록에서 빠지고, 읽을 수 없는 줄은 건너뜁니다. 어느 쪽이든 무엇이 잘못되었는지(파일과 줄)는 세션의 로그(데이터 폴더의 `logs/sessions/`)에 기록되며, 배경 위에서 글자가 읽기 어려울 때는 경고도 남습니다.

### 가장 짧은 테마

세 줄입니다. 이름, 바탕이 되는 테마, 강조색. 나머지(포커스 링, 스위치, 버튼, 선택한 탭)는 글자가 읽히도록 유지하면서 Pulka가 알아서 계산합니다.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### 파일에 쓸 수 있는 것

```ini
# Shown in the list
name = Dusk
author = You

# What it starts from: light, dark, one of the palettes above
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) or another file of the folder. Dark if absent.
inherit = dark

# A few colours, from which every other one is worked out
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- 색은 `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)`, `rgba(r, g, b, a)`(`a`는 0~1)로 씁니다.
- `[light]`와 `[dark]` 섹션에는 한 테마에만 해당하는 것을 씁니다. 둘 다 있으면 파일은 *환경 설정 › 외관 › 테마*를 따릅니다.
- `[colors]`는 키로 색 하나하나를 지정합니다(목록은 [Aurore의 테마 가이드](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)에 있습니다). 가장 조용한 글자는 `cadran/text3`, 사이드바는 `aurore/sidebar/background`처럼 씁니다.
- `counterpart = other.theme`(또는 팔레트, `builtin:ocean`)은 한 테마용으로만 만든 파일에서, 다른 테마를 위한 파일, 즉 라이트나 다크에서 같은 모양을 가리킵니다. 다른 테마를 고르면 그쪽으로 바뀝니다.
- `icon = moon`은 팔레트 목록의 그 줄에 표시되는 모티프입니다. `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle`(기본값), 또는 [Aurore의 아이콘](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format) 중 아무거나.
- `background_image = picture.jpg`는 모든 화면 뒤에 이미지를 둡니다. 이미지와 그것을 쓰는 키는 [아래](#테마-폴더와-이미지)에 있습니다.
- `@include other.inc`는 폴더에 있는 다른 파일의 줄을 그 자리에서 읽습니다(목록에 나타나지 않도록 `.inc`로 이름을 지으세요).
- `#`로 시작하는 줄은 주석입니다. 뒤에 나온 줄이 앞의 줄보다 우선합니다.

### Pulka 고유의 색

Aurore의 키 외에도 파일은 로딩 화면 다이얼의 색을 지정할 수 있습니다.

| 키 | 설명 |
|---|---|
| `pulka/dial/line` | 고리와 분 눈금, 흐리게 그려집니다 |
| `pulka/dial/track` | 그날의 트랙 |
| `pulka/dial/teal` | 빛과 그날의 호, 흐리게 |

그 밖에 로딩 화면은 테마의 배경(또는 배경 이미지)과 글자를 따릅니다. Pulka의 로고는 테마가 자체 로고(아래)를 제공하지 않는 한 자기 색을 유지합니다.

### 한 파일에 테마 둘

이 테마는 라이트 테마에서는 밝고 다크 테마에서는 어둡습니다.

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

## 테마 폴더와 이미지

이미지가 있는 테마는 `themes/` 안의 폴더이며 테마 이름을 따서 짓고, `theme.theme` 파일과 이미지(PNG 또는 JPEG)를 그 옆이나 하위 폴더에 담습니다.

```
config/boreale/pulka/themes/
├── mint.theme          # a single file
└── nightfall/          # a theme folder
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

이미지는 테마 파일을 기준으로 한 경로로 지정하며 테마 폴더 안에 있어야 합니다. 절대 경로, 폴더 밖으로 나가는 `..`, 폴더 밖의 파일로 가는 링크는 거부되고 그 줄은 건너뜁니다(어느 줄인지는 세션의 로그에 있습니다). 아래의 각 키는 맨 위에 써서 두 테마 모두에, 또는 `[light]`나 `[dark]`에 써서 한 테마에만 적용할 수 있습니다. `none`은 테마가 상속한 이미지를 없앱니다. 이 키들이 없으면 아무것도 바뀌지 않습니다.

**배경**

| 키 | 값 | 설명 |
|---|---|---|
| `background_image` | 이미지, 또는 `none` | 로딩 화면을 포함한 모든 화면 뒤 |
| `background_fit` | `cover`(기본값), `contain`, `tile`, `center` | `cover`는 화면을 채우며 가장자리가 잘립니다. `contain`은 전체를 보여 줍니다. `tile`은 반복합니다. `center`는 그대로 가운데에 둡니다 |
| `background_dim` | 0~1(기본값 0.35) | 글자가 읽히도록 이미지 위에 덮는 테마 배경색의 베일. 0이면 이미지가 그대로 보입니다 |
| `surface_opacity` | 0~1(기본값 1) | 카드, 타일, 칩, 사이드바, 시트가 이미지 위에서 얼마나 불투명한지. 1보다 작으면 그 뒤로 이미지가 조금 비칩니다 |

복잡하거나 밝은 이미지에는 더 짙은 베일(0.5~0.7)이 필요합니다. 베일을 씌운 이미지 위에서 글자가 읽기 어려우면 세션의 로그가 경고합니다.

**로고, 아이콘, Pulka의 이미지**

| 키 | 설명 |
|---|---|
| `logo` | 헤더와 정보 화면의 Pulka 마크, 그리고 로딩 화면의 아이콘. 정사각형에 맞춰 들어갑니다 |
| `icon.<name>` | 화면의 아이콘 중 하나(`settings`, `info`, `gamepad`…: [이름 목록](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)). `icon.<name>.tint = true`는 흰색(또는 검은색) 모양을 그 순간의 아이콘 색으로 그립니다 |
| `image.pulka/cover/placeholder` | 커버가 없는 게임의 이미지([Pulka 고유의 이미지](#pulka-고유의-이미지)) |
| `preview` | 색 견본 대신 팔레트 목록에 표시되는 테마의 썸네일. 정사각형 이미지, 72 × 72 이상 |

**장식**

| 키 | 설명 |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | 헤더, 사이드바, 또는 대화 상자와 시트의 패널 위, 글자 아래에 놓는 이미지. 흐리게 하세요 |
| `decor.top`, `decor.bottom` | 화면의 위쪽이나 아래쪽 가장자리를 따라 화면 뒤에 놓는 띠(고드름, 가랜드, 눈더미): 투명도가 있는 PNG로, 헤더의 처음 30 단위 또는 푸터의 마지막 20 단위 이내 |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | 각각이 영역을 채우는 방식(`background_fit`와 같음), 불투명도, 띠의 높이 |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles`, 또는 `none` |
| `particles_density` | `low`(기본값), `medium`, `high`, 또는 0~1 |
| `particles_color` | 쉼표로 구분한 최대 다섯 가지 색(기본값은 팔레트에서) |
| `particles_speed`, `particles_layer` | 0.25~4배의 속도. `back`(기본값: 화면 뒤, 카드 사이) 또는 `front`(화면 위, 더 흐리게) |

입자는 계절 팔레트(위)와 같은 규칙을 따릅니다. 움직임이 허용될 때만 움직이며, *움직임 줄이기*이거나 *자동*에서 손에 들고 있을 때는 움직이지 않고, 버튼을 누르지 않은 채 1분이 지나면 멈춥니다. 자세한 내용은 Aurore의 [테마 가이드](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures)에 있습니다.

### Pulka 고유의 이미지

테마 폴더(위)는 Pulka의 다음 이미지를 교체할 수 있습니다(`image.<key> = file.png`, 테마 폴더 안, PNG 또는 JPEG).

| 키 | 설명 | 없을 때 |
|---|---|---|
| `pulka/cover/placeholder` | 커버가 없는 게임이 라이브러리, 카탈로그, 홈 탭, 다운로드, 그리고 그 페이지에서 보여 주는 것. 이미지가 커버의 정사각형을 채우고(가장자리는 잘리고, 가운데 정렬, 모서리는 둥글게), 최대 512 × 512로 만듭니다 | 커버 바탕 위의 게임 패드 |

테마의 `logo`는 헤더와 정보 화면의 Pulka 마크, 그리고 로딩 화면의 아이콘(같은 빛 위에)을 대신합니다.

### 예: Nightfall

밤과 새벽의 달빛 하늘을 담은 완전한 테마 폴더가 Pulka 저장소에 있습니다. [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall)입니다. 이미지는 `tools/make_example_theme.py`가 그리며 각각 수십 KB입니다.

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # the background, at night and at dawn
├── logo-dark.png, logo-light.png  # the logo, 256 × 256
├── cover.png                      # a game without a cover, 512 × 512
├── preview.png                    # its thumbnail in the palette list, 128 × 128
└── stars-night.png, stars-day.png # the dialogs' faint pattern, tiled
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

설치하려면 `nightfall` 폴더 전체를 SD 카드의 `config/boreale/pulka/themes/`(`sd:/config/boreale/pulka/themes/nightfall/theme.theme`)에 복사한 다음 *환경 설정 › 외관 › 팔레트*에서 *Nightfall*을 고르세요. 두 테마가 모두 있으므로 *환경 설정 › 외관 › 테마*로 밤이나 새벽을 고릅니다. 직접 만든 테마의 바탕으로 쓰려면 다른 폴더 이름으로 복사하고, `name`을 바꾸고, 이미지를 교체하세요.

## 문제가 있어 보일 때

- 팔레트가 목록에 없음: 파일이 `.theme`로 끝나는지, SD 카드의 `config/boreale/pulka/themes/`에 있는지 확인하고, Pulka가 읽지 못한 것은 세션의 로그를 보세요.
- 테마 폴더가 목록에 없음: 파일 이름이 폴더 바로 안의 `theme.theme`여야 합니다. 지정한 이미지가 없어도 목록에서 빠집니다(로그에 어느 것인지 나옵니다).
- 이미지가 표시되지 않음: PNG나 JPEG(WebP 아님)여야 하고, 테마 폴더 안에 있어야 하며, 쓴 그대로의 이름(대소문자 포함)이어야 합니다.
- 입자가 없음: *환경 설정 › 외관 › 시각 효과*가 *항상 전체*이거나, *자동*에서 TV에 연결되어 있을 때만 움직이며, 버튼을 누르지 않은 채 1분이 지나면 멈춥니다.
- 글자를 읽기 어려움: 로그가 어떤 배경 위의 어떤 색이 얼마나 문제인지 알려 줍니다. 둘 중 하나를 바꾸세요.
- Pulka 자체의 색으로 돌아가려면: *환경 설정 › 외관 › 팔레트 › 기본값*.
