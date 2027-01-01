<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# Temas

O Pulka tira todas as cores do tema: o tema claro ou escuro e, por cima dele, uma **paleta**. A paleta pode ser a do próprio Pulka, uma das que vêm com ele, ou um tema seu: um arquivo de cores, ou uma pasta que também traz imagens (um fundo, um logo, a imagem de um jogo sem capa, decorações). Uma mudança aparece na hora, em todas as telas, sem reiniciar.

## Escolher uma paleta

*Preferências › Aparência › Paleta* lista:

- **Padrão**: as cores do próprio Pulka, azul-marinho ou branco frio.
- As paletas que vêm com o Pulka:

  | Paleta | Tema | Como ela é |
  |---|---|---|
  | Paisagem | claro e escuro | A noite de auroras boreais sobre um lago, ou o amanhecer dele no tema claro, como nos sites da Boréale, atrás de todas as telas; os cartões a deixam aparecer um pouco |
  | Alto contraste escuro | escuro | Branco sobre preto, um anel de foco amarelo, mais grosso |
  | Alto contraste claro | claro | Preto sobre branco, um anel de foco azul-escuro, mais grosso |
  | Oceano | escuro | Azul profundo, um destaque azul-céu |
  | Ametista | claro e escuro | Violeta, acompanhando o tema escolhido |
  | Areia | claro | Papel quente, um destaque terracota |
  | Inverno, Dia dos Namorados, Ano-Novo Lunar, Primavera, Verão, Outono, Halloween, Natal, Réveillon | claro e escuro | Uma para cada estação e festa: geada e prata, rosa, laca vermelha e ouro, flores de cerejeira, mar e pôr do sol, bordo, abóbora em uma noite violeta, pinheiro e ouro, meia-noite e champanhe |
  | Sazonal | claro e escuro | A do dia, pelo calendário: Halloween a partir de 17 de outubro, Natal em dezembro, e assim por diante. Ela muda sozinha: no dia em que começa uma estação ou uma festa, as telas adotam a paleta dela à meia-noite, ou assim que o console sai do repouso. As estações são as do hemisfério norte; o [guia de temas do Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons) (em inglês) traz os dias exatos |

- Os seus próprios temas (abaixo), pelos nomes deles.

Cada linha mostra uma amostra das cores da paleta, o fundo dela com a superfície como um anel e o motivo dela no destaque (um floco de neve para Inverno, uma abóbora para Halloween, uma onda para Oceano…), ou a miniatura do próprio tema quando ele tem uma.

As estações e as festas também têm algumas partículas que flutuam suavemente atrás das telas: neve para Inverno e Natal, pétalas para Primavera, folhas para Outono, brasas para Halloween, confete para Réveillon, corações para Dia dos Namorados, brilhos dourados para Ano-Novo Lunar (nenhuma no Verão). Elas só se movem enquanto o movimento é permitido: com *Preferências › Aparência › Efeitos visuais* em *Menos movimento*, ou em *Automático* com o console na mão, a paleta aparece sem elas. Depois de um minuto sem nenhum botão pressionado, elas se apagam e param, e voltam no próximo toque.

A mesma lista está no fim de *Preferências › Aparência › Tema* e do botão de tema no cabeçalho (ou **−**, depois *Tema*). Uma paleta feita para um tema só (Oceano, Areia, as de alto contraste) também muda o Pulka para esse tema; uma feita para os dois acompanha *Preferências › Aparência › Tema*. Escolher o outro tema muda então a paleta também: para a outra metade dela quando ela tem uma (Alto contraste claro e Alto contraste escuro), senão de volta para Padrão; o seletor de tema mostra qual antes. A escolha fica guardada em [`config.json`](../config.md) (`theme_file`).

## Seus próprios temas

Um tema é um pequeno arquivo de texto cujo nome termina em `.theme` ou, quando tem imagens, uma pasta com o arquivo dele, chamado `theme.theme`, e as imagens ([abaixo](#pastas-de-tema-e-imagens)). Coloque-o na pasta `themes` da pasta de dados do Pulka:

- no console: `sd:/config/boreale/pulka/themes/` (crie a pasta: o Pulka não a cria);
- no simulador de desktop: `pulka_data/themes/`, ao lado de `config.json`.

Depois abra *Preferências › Aparência › Paleta* de novo: o tema aparece listado pelo `name` dele. Um arquivo que o Pulka não consegue ler de jeito nenhum fica fora da lista; uma linha que ele não consegue ler é ignorada. Nos dois casos, o que estava errado (o arquivo e a linha) é escrito no log da sessão (`logs/sessions/` na pasta de dados), com um aviso quando um texto seria difícil de ler sobre o fundo dele.

### O mais curto

Três linhas: um nome, o tema de que ele parte e uma cor de destaque. O Pulka calcula o resto (o anel de foco, os interruptores, os botões, a aba escolhida), mantendo o texto legível.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### O que um arquivo pode dizer

```ini
# Mostrado na lista
name = Dusk
author = You

# O ponto de partida: light, dark, uma das paletas acima
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) ou outro arquivo da pasta. Escuro se ausente.
inherit = dark

# Algumas cores, de que todas as outras são calculadas
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- As cores se escrevem `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)` ou `rgba(r, g, b, a)` (`a` de 0 a 1).
- As seções `[light]` e `[dark]` guardam o que vale para um tema só: com as duas, o arquivo acompanha *Preferências › Aparência › Tema*.
- `[colors]` define qualquer cor isolada pela chave dela (a lista está no [guia de temas do Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key), em inglês), como `cadran/text3` para o texto mais discreto ou `aurore/sidebar/background` para a barra lateral.
- `counterpart = other.theme` (ou uma paleta, `builtin:ocean`), em um arquivo feito para um tema só: o arquivo com o outro tema, o mesmo visual em claro ou escuro. Escolher o outro tema muda para ele.
- `icon = moon` é o motivo que a linha dele mostra na lista de paletas: `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle` (o padrão), ou qualquer outro dos [ícones do Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format).
- `background_image = picture.jpg` põe uma imagem atrás de todas as telas; as imagens e as chaves que as usam estão [abaixo](#pastas-de-tema-e-imagens).
- `@include other.inc` lê as linhas de outro arquivo da pasta naquele ponto (dê a ele o nome `.inc`, para que não seja listado).
- As linhas que começam com `#` são comentários; uma linha posterior prevalece sobre uma anterior.

### As cores próprias do Pulka

Além das chaves do Aurore, um arquivo pode definir as cores do mostrador da tela de carregamento:

| Chave | O quê |
|---|---|
| `pulka/dial/line` | Os anéis e os minutos dele, desenhados fracos |
| `pulka/dial/track` | A trilha do dia |
| `pulka/dial/teal` | O brilho dele e o arco do dia, fracos |

A tela de carregamento, de resto, usa o fundo (ou a imagem de fundo) e o texto do tema. O logo do Pulka mantém as próprias cores, a menos que o tema traga um logo próprio (abaixo).

### Dois temas em um arquivo

Este é claro no tema claro e escuro no tema escuro:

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

## Pastas de tema e imagens

Um tema com imagens é uma pasta em `themes/`, com o nome do tema, que contém o arquivo dele `theme.theme` e as imagens (PNG ou JPEG), ao lado dele ou em subpastas:

```
config/boreale/pulka/themes/
├── mint.theme          # um arquivo simples
└── nightfall/          # uma pasta de tema
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

Uma imagem é nomeada em relação ao arquivo do tema e precisa ficar na pasta do tema: um caminho absoluto, um `..` que saia dela ou um link para um arquivo fora dela é recusado, e a linha é ignorada (o log da sessão diz qual). Cada chave abaixo pode ser escrita no topo, para os dois temas, ou em `[light]` ou `[dark]` para um só; `none` tira uma imagem que o tema herda. Sem essas chaves, nada muda.

**O fundo**

| Chave | Valores | O quê |
|---|---|---|
| `background_image` | uma imagem, ou `none` | Atrás de todas as telas, a de carregamento incluída |
| `background_fit` | `cover` (o padrão), `contain`, `tile`, `center` | `cover` preenche a tela, cortada nas bordas; `contain` a mostra inteira; `tile` a repete; `center` a põe no meio como está |
| `background_dim` | 0 a 1 (0,35 por padrão) | Um véu da cor de fundo do tema sobre a imagem, para que o texto seja legível: 0 mostra a imagem como ela é |
| `surface_opacity` | 0 a 1 (1 por padrão) | Quão opacos são os cartões, blocos, chips, a barra lateral e as fichas sobre a imagem: abaixo de 1, a imagem aparece um pouco através deles |

Uma imagem carregada ou clara pede um véu mais forte (0,5 a 0,7). O log da sessão avisa quando o texto ficaria difícil de ler sobre a imagem sob o véu.

**O logo, os ícones e as imagens do Pulka**

| Chave | O quê |
|---|---|
| `logo` | A marca do Pulka no cabeçalho e em Sobre, e o ícone dele na tela de carregamento, ajustados ao quadrado deles |
| `icon.<name>` | Um dos ícones das telas (`settings`, `info`, `gamepad`…: [os nomes](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images), em inglês); `icon.<name>.tint = true` desenha uma forma branca (ou preta) na cor do momento do ícone |
| `image.pulka/cover/placeholder` | A imagem de um jogo sem capa ([as imagens próprias do Pulka](#as-imagens-próprias-do-pulka)) |
| `preview` | A miniatura do tema na lista de paletas, no lugar da amostra das cores dele: uma imagem quadrada, de 72 × 72 no mínimo |

**Decorações**

| Chave | O quê |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | Uma imagem sobre o cabeçalho, a barra lateral ou o painel dos diálogos e fichas, sob o texto deles: mantenha-a fraca |
| `decor.top`, `decor.bottom` | Uma faixa ao longo da borda superior ou inferior da tela, atrás das telas (pingentes de gelo, uma guirlanda, um monte de neve): um PNG com transparência, dentro das 30 primeiras unidades do cabeçalho ou das 20 últimas do rodapé |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | Como cada uma preenche a área dela (como `background_fit`), a opacidade dela, a altura de uma faixa |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles`, ou `none` |
| `particles_density` | `low` (o padrão), `medium`, `high`, ou 0 a 1 |
| `particles_color` | Até cinco cores, separadas por vírgulas (da paleta por padrão) |
| `particles_speed`, `particles_layer` | 0,25 a 4 vezes mais rápido; `back` (o padrão: atrás das telas, entre os cartões) ou `front` (sobre eles, mais fraco) |

As partículas seguem as mesmas regras das paletas sazonais (acima): só se movem enquanto o movimento é permitido, nunca com *Menos movimento* ou com o console na mão em *Automático*, e param depois de um minuto sem nenhum botão pressionado. O [guia de temas do Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures) (em inglês) traz todos os detalhes.

### As imagens próprias do Pulka

Uma pasta de tema (acima) pode substituir estas imagens do Pulka (`image.<key> = file.png`, na pasta do tema, PNG ou JPEG):

| Chave | O quê | Sem ela |
|---|---|---|
| `pulka/cover/placeholder` | O que um jogo sem capa mostra, na Biblioteca, no Catálogo, na aba Início, nos Downloads e na página dele: a imagem preenche o quadrado da capa (cortada nas bordas, centralizada, com os cantos arredondados); feita com no máximo 512 × 512 | Um controle no fundo da capa |

O `logo` do tema ocupa o lugar da marca do Pulka no cabeçalho e em Sobre, e do ícone dele na tela de carregamento (sobre o mesmo brilho).

### Um exemplo: Nightfall

Uma pasta de tema completa, um céu enluarado à noite e ao amanhecer, está no repositório do Pulka: [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall). As imagens dela são desenhadas por `tools/make_example_theme.py`, algumas dezenas de KB cada:

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # o fundo, à noite e ao amanhecer
├── logo-dark.png, logo-light.png  # o logo, 256 × 256
├── cover.png                      # um jogo sem capa, 512 × 512
├── preview.png                    # a miniatura dele na lista de paletas, 128 × 128
└── stars-night.png, stars-day.png # o padrão fraco dos diálogos, repetido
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

Para instalá-lo: copie a pasta `nightfall` inteira para `config/boreale/pulka/themes/` no cartão SD (`sd:/config/boreale/pulka/themes/nightfall/theme.theme`) e depois escolha *Nightfall* em *Preferências › Aparência › Paleta*. Ele tem os dois temas: *Preferências › Aparência › Tema* escolhe a noite ou o amanhecer. Para começar um tema seu, copie-o com outro nome de pasta, mude o `name` dele e troque as imagens.

## Se algo parecer errado

- A paleta não aparece na lista: confira se o arquivo termina em `.theme`, está em `config/boreale/pulka/themes/` no cartão SD, e veja no log da sessão o que o Pulka não conseguiu ler.
- Uma pasta de tema não aparece na lista: o arquivo dela precisa se chamar `theme.theme`, logo dentro da pasta; uma imagem que ela nomeia e que não está lá também a deixa de fora (o log diz qual).
- Uma imagem não aparece: ela precisa ser um PNG ou um JPEG (não WebP) dentro da pasta do tema, com o nome escrito exatamente como está (maiúsculas e minúsculas incluídas).
- Sem partículas: elas só se movem com *Preferências › Aparência › Efeitos visuais* em *Sempre completos*, ou em *Automático* na TV, e pausam depois de um minuto sem nenhum botão pressionado.
- Um texto é difícil de ler: o log diz qual cor sobre qual fundo, e por quanto; mude uma das duas.
- Para voltar às cores do próprio Pulka: *Preferências › Aparência › Paleta › Padrão*.
