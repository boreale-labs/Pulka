<!-- translated from docs/themes.md, sha256 178e37a40bad -->
# Temas

O Pulka tira todas as cores do seu tema: o tema claro ou escuro e, por cima, uma **paleta**. A paleta pode ser a do próprio Pulka, uma das paletas que vêm com ele, ou um tema seu: um ficheiro de cores, ou uma pasta que traz também imagens (um fundo, um logótipo, a imagem de um jogo sem capa, decorações). Uma alteração vê-se de imediato, em todos os ecrãs, sem reiniciar.

## Escolher uma paleta

*Preferências › Aspeto › Paleta* lista:

- **Predefinida**: as cores do próprio Pulka, azul-marinho ou branco frio.
- As paletas que vêm com o Pulka:

  | Paleta | Tema | Aspeto |
  |---|---|---|
  | Paisagem | claro e escuro | A noite de auroras boreais sobre um lago, ou o seu amanhecer no tema claro, como nos sites da Boréale, atrás de cada ecrã; os cartões deixam-na transparecer um pouco |
  | Alto contraste escuro | escuro | Branco sobre preto, um anel de foco amarelo, mais grosso |
  | Alto contraste claro | claro | Preto sobre branco, um anel de foco azul-escuro, mais grosso |
  | Oceano | escuro | Azul profundo, um destaque azul-céu |
  | Ametista | claro e escuro | Violeta, conforme o tema escolhido |
  | Areia | claro | Papel quente, um destaque cor de terracota |
  | Inverno, Dia dos Namorados, Ano Novo Lunar, Primavera, Verão, Outono, Halloween, Natal, Passagem de ano | claro e escuro | Uma para cada estação e festividade: gelo e prata, rosa, laca vermelha e ouro, flores de cerejeira, mar e pôr do sol, bordo, abóbora numa noite violeta, pinheiro e ouro, meia-noite e champanhe |
  | Conforme a estação | claro e escuro | A do dia, segundo o calendário: Halloween a partir de 17 de outubro, Natal em dezembro, e assim por diante. Muda sozinha: no dia em que começa uma estação ou uma festividade, os ecrãs adotam a sua paleta à meia-noite, ou assim que a consola acorda. As estações são as do hemisfério norte; o [guia de temas](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-seasons) do Aurore tem os dias exatos |

- Os seus próprios temas (abaixo), pelos seus nomes.

Cada linha mostra uma amostra das cores da paleta, o seu fundo com a sua superfície como um anel e o seu motivo no seu destaque (um floco de neve para o Inverno, uma abóbora para o Halloween, uma onda para o Oceano…), ou a miniatura do próprio tema quando tem uma.

As estações e as festividades têm também algumas partículas que flutuam suavemente atrás dos ecrãs: neve para o Inverno e o Natal, pétalas para a Primavera, folhas para o Outono, brasas para o Halloween, confetes para a Passagem de ano, corações para o Dia dos Namorados, faíscas douradas para o Ano Novo Lunar (nenhuma no Verão). Só se movem enquanto o movimento é permitido: com *Preferências › Aspeto › Efeitos visuais* em *Menos movimento*, ou em *Automático* com a consola na mão, a paleta aparece sem elas. Passado um minuto sem premir um botão, desvanecem-se e param, e voltam com a pressão seguinte.

A mesma lista está no fim de *Preferências › Aspeto › Tema* e do botão de tema no cabeçalho (ou **−** e depois *Tema*). Uma paleta feita para um só tema (Oceano, Areia, as de alto contraste) também muda o Pulka para esse tema; uma feita para ambos segue *Preferências › Aspeto › Tema*. Escolher o outro tema muda então também a paleta: para a sua outra metade quando a tem (Alto contraste claro e Alto contraste escuro), senão de volta para Predefinida; o seletor de tema mostra qual antes. A escolha é guardada em [`config.json`](../config.md) (`theme_file`).

## Os seus próprios temas

Um tema é um pequeno ficheiro de texto cujo nome termina em `.theme` ou, quando tem imagens, uma pasta que contém o seu ficheiro, chamado `theme.theme`, e as suas imagens ([abaixo](#pastas-de-tema-e-imagens)). Coloque-o na pasta `themes` da pasta de dados do Pulka:

- na consola: `sd:/config/boreale/pulka/themes/` (crie a pasta: o Pulka não o faz);
- no simulador para computador: `pulka_data/themes/`, ao lado de `config.json`.

Depois abra *Preferências › Aspeto › Paleta* de novo: o tema aparece listado pelo seu `name`. Um ficheiro que o Pulka não consegue ler de todo fica de fora da lista; uma linha que não consegue ler é ignorada. Em ambos os casos, o que estava mal (o ficheiro e a linha) é escrito no registo da sessão (`logs/sessions/` na pasta de dados), com um aviso quando um texto seria difícil de ler sobre o seu fundo.

### O mais curto

Três linhas: um nome, o tema de que parte e uma cor de destaque. O Pulka calcula o resto (o anel de foco, os interruptores, os botões, o separador escolhido), mantendo o texto legível.

```ini
name = Mint
inherit = dark
accent = #3ddc97
```

### O que um ficheiro pode dizer

```ini
# Mostrado na lista
name = Dusk
author = You

# De onde parte: light, dark, uma das paletas acima
# (builtin:ocean, builtin:sand, builtin:amethyst, builtin:high-contrast-dark,
# builtin:high-contrast-light) ou outro ficheiro da pasta. Dark se ausente.
inherit = dark

# Algumas cores, a partir das quais todas as outras são calculadas
background = #1b1626
surface = #251e33
text = #f1ecf8
accent = #ff8fab
warning = #ffc861
danger = #ff6b6b
```

- As cores escrevem-se `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(r, g, b)` ou `rgba(r, g, b, a)` (`a` de 0 a 1).
- As secções `[light]` e `[dark]` contêm o que é só para um tema: com ambas, o ficheiro segue *Preferências › Aspeto › Tema*.
- `[colors]` define qualquer cor isolada pela sua chave (a lista está no [guia de temas do Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#every-key)), como `cadran/text3` para o texto mais discreto ou `aurore/sidebar/background` para a barra lateral.
- `counterpart = other.theme` (ou uma paleta, `builtin:ocean`), num ficheiro feito para um só tema: o ficheiro com o outro tema, o mesmo aspeto em claro ou escuro. Escolher o outro tema passa para ele.
- `icon = moon` é o motivo que a sua linha mostra na lista de paletas: `snowflake`, `heart`, `lantern`, `blossom`, `sun`, `wave`, `leaf`, `pumpkin`, `tree`, `firework`, `gem`, `dune`, `contrast`, `moon`, `bolt`, `sparkle` (o predefinido), ou qualquer outro dos [ícones do Aurore](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#the-format).
- `background_image = picture.jpg` põe uma imagem atrás de cada ecrã; as imagens e as chaves que as usam estão [abaixo](#pastas-de-tema-e-imagens).
- `@include other.inc` lê as linhas de outro ficheiro da pasta nesse ponto (chame-lhe `.inc`, para que não seja listado).
- As linhas que começam por `#` são comentários; uma linha posterior prevalece sobre uma anterior.

### As cores do próprio Pulka

Além das chaves do Aurore, um ficheiro pode definir as cores do mostrador do ecrã de carregamento:

| Chave | O quê |
|---|---|
| `pulka/dial/line` | Os seus anéis e minutos, desenhados esbatidos |
| `pulka/dial/track` | A pista do dia |
| `pulka/dial/teal` | O seu brilho e o arco do dia, esbatidos |

Fora isso, o ecrã de carregamento usa o fundo do tema (ou a sua imagem de fundo) e o texto. O logótipo do Pulka mantém as suas próprias cores, a menos que o tema traga um logótipo seu (abaixo).

### Dois temas num só ficheiro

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

Um tema com imagens é uma pasta em `themes/`, com o nome do tema, que contém o seu ficheiro `theme.theme` e as suas imagens (PNG ou JPEG), ao lado dele ou em subpastas:

```
config/boreale/pulka/themes/
├── mint.theme          # um único ficheiro
└── nightfall/          # uma pasta de tema
    ├── theme.theme
    ├── night.jpg
    └── logo-dark.png
```

Uma imagem é nomeada em relação ao ficheiro do tema e tem de ficar na pasta do tema: um caminho absoluto, um `..` que saia dela ou uma ligação para um ficheiro fora dela é recusado, e a linha é ignorada (o registo da sessão diz qual). Cada chave abaixo pode ser escrita no topo, para ambos os temas, ou em `[light]` ou `[dark]` para um só; `none` retira uma imagem que o tema herda. Sem estas chaves, nada muda.

**O fundo**

| Chave | Valores | O quê |
|---|---|---|
| `background_image` | uma imagem, ou `none` | Atrás de cada ecrã, incluindo o ecrã de carregamento |
| `background_fit` | `cover` (o predefinido), `contain`, `tile`, `center` | `cover` preenche o ecrã, cortada nos bordos; `contain` mostra-a inteira; `tile` repete-a; `center` põe-a ao meio tal como está |
| `background_dim` | 0 a 1 (0,35 por predefinição) | Um véu da cor de fundo do tema sobre a imagem, para que o texto se leia: 0 mostra a imagem tal como está |
| `surface_opacity` | 0 a 1 (1 por predefinição) | Quão opacos são os cartões, mosaicos, etiquetas, a barra lateral e as folhas sobre a imagem: abaixo de 1, a imagem transparece um pouco através deles |

Uma imagem carregada ou clara pede um véu mais forte (0,5 a 0,7). O registo da sessão avisa quando o texto se leria mal sobre a imagem sob o seu véu.

**O logótipo, os ícones e as imagens do Pulka**

| Chave | O quê |
|---|---|
| `logo` | A marca do Pulka no cabeçalho e em Sobre, e o seu ícone no ecrã de carregamento, ajustados ao seu quadrado |
| `icon.<name>` | Um dos ícones dos ecrãs (`settings`, `info`, `gamepad`…: [os nomes](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#logos-and-images)); `icon.<name>.tint = true` desenha uma forma branca (ou preta) na cor do momento do ícone |
| `image.pulka/cover/placeholder` | A imagem de um jogo sem capa ([as imagens do próprio Pulka](#as-imagens-do-próprio-pulka)) |
| `preview` | A miniatura do tema na lista de paletas, em vez da amostra das suas cores: uma imagem quadrada, de 72 × 72 pelo menos |

**Decorações**

| Chave | O quê |
|---|---|
| `backdrop.header`, `backdrop.sidebar`, `backdrop.dialog` | Uma imagem sobre o cabeçalho, a barra lateral, ou o painel dos diálogos e folhas, sob o seu texto: mantenha-a esbatida |
| `decor.top`, `decor.bottom` | Uma faixa ao longo do bordo superior ou inferior do ecrã, atrás dos ecrãs (pingentes de gelo, uma grinalda, um monte de neve): um PNG com transparência, dentro das primeiras 30 unidades do cabeçalho ou das últimas 20 do rodapé |
| `<key>_fit`, `<key>_opacity`, `decor.top_height`, `decor.bottom_height` | Como cada uma preenche a sua área (como `background_fit`), a sua opacidade, a altura de uma faixa |
| `particles` | `snow`, `leaves`, `petals`, `embers`, `confetti`, `sparkles`, `hearts`, `bubbles`, ou `none` |
| `particles_density` | `low` (o predefinido), `medium`, `high`, ou 0 a 1 |
| `particles_color` | Até cinco cores, separadas por vírgulas (da paleta por predefinição) |
| `particles_speed`, `particles_layer` | 0,25 a 4 vezes mais depressa; `back` (o predefinido: atrás dos ecrãs, entre os cartões) ou `front` (sobre eles, mais esbatidas) |

As partículas seguem as mesmas regras que as das paletas sazonais (acima): só se movem enquanto o movimento é permitido, nunca com *Menos movimento* ou na mão em *Automático*, e param passado um minuto sem premir um botão. O [guia de temas](https://github.com/boreale-labs/Aurore/blob/main/docs/themes.md#theme-folders-and-pictures) do Aurore tem todos os pormenores.

### As imagens do próprio Pulka

Uma pasta de tema (acima) pode substituir estas imagens do Pulka (`image.<key> = file.png`, na pasta do tema, PNG ou JPEG):

| Chave | O quê | Sem ela |
|---|---|---|
| `pulka/cover/placeholder` | O que um jogo sem capa mostra, na Biblioteca, no Catálogo, no separador Início, nas Transferências e na sua página: a imagem preenche o quadrado da capa (cortada nos bordos, centrada, com os cantos arredondados); feita com 512 × 512 no máximo | Um comando de jogos sobre o fundo da capa |

O `logo` do tema ocupa o lugar da marca do Pulka no cabeçalho e em Sobre, e do seu ícone no ecrã de carregamento (sobre o mesmo brilho).

### Um exemplo: Nightfall

Uma pasta de tema completa, um céu enluarado de noite e ao amanhecer, está no repositório do Pulka: [`docs/examples/themes/nightfall`](https://github.com/boreale-labs/Pulka/tree/main/docs/examples/themes/nightfall). As suas imagens são desenhadas por `tools/make_example_theme.py`, algumas dezenas de KB cada:

```
nightfall/
├── theme.theme
├── night.jpg, day.jpg             # o fundo, de noite e ao amanhecer
├── logo-dark.png, logo-light.png  # o logótipo, 256 × 256
├── cover.png                      # um jogo sem capa, 512 × 512
├── preview.png                    # a sua miniatura na lista de paletas, 128 × 128
└── stars-night.png, stars-day.png # o padrão esbatido dos diálogos, em mosaico
```

```ini
# Nightfall: a pasta de tema de exemplo de docs/themes.md. As suas imagens são
# desenhadas por tools/make_example_theme.py. Copie a pasta inteira para
# config/boreale/pulka/themes/ no cartão SD.
name = Nightfall
author = Pulka
version = 1.0
description = A moonlit sky behind every screen, at night or at dawn.
icon = moon

# A miniatura do seletor, e a imagem de um jogo sem capa
preview = preview.png
image.pulka/cover/placeholder = cover.png

# Atrás de cada ecrã: a imagem preenche a janela, os cartões deixam-na transparecer um pouco
background_fit = cover
surface_opacity = 0.88

# Um padrão esbatido de estrelas nos diálogos, e algumas faíscas a flutuar
# (nunca com Preferências › Aspeto › Efeitos visuais em Menos movimento)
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

Para o instalar: copie a pasta `nightfall` inteira para `config/boreale/pulka/themes/` no cartão SD (`sd:/config/boreale/pulka/themes/nightfall/theme.theme`) e depois escolha *Nightfall* em *Preferências › Aspeto › Paleta*. Tem ambos os temas: *Preferências › Aspeto › Tema* escolhe a noite ou o amanhecer. Para começar um tema seu, copie-o com outro nome de pasta, altere o seu `name` e substitua as imagens.

## Se algo parecer errado

- A paleta não está listada: verifique se o ficheiro termina em `.theme`, se está em `config/boreale/pulka/themes/` no cartão SD, e veja o registo da sessão para saber o que o Pulka não conseguiu ler.
- Uma pasta de tema não está listada: o seu ficheiro tem de se chamar `theme.theme`, mesmo dentro da pasta; uma imagem que ele nomeia e que não está lá também a deixa de fora (o registo diz qual).
- Uma imagem não aparece: tem de ser um PNG ou um JPEG (não WebP) dentro da pasta do tema, com o nome tal como está escrito (maiúsculas e minúsculas incluídas).
- Sem partículas: só se movem com *Preferências › Aspeto › Efeitos visuais* em *Sempre completos*, ou em *Automático* na TV, e param passado um minuto sem premir um botão.
- Um texto é difícil de ler: o registo diz que cor sobre que fundo, e por quanto; altere uma das duas.
- Para voltar às cores do próprio Pulka: *Preferências › Aspeto › Paleta › Predefinida*.
