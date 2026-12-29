# Avatar Studio Native — núcleo C++ (etapa 28, 0.28.3)

Bibliotecas raster e de composição C++20, sem Lua, Qt, GPU ou WebView.
A interface Win32 nativa chama diretamente as bibliotecas C++.
A leitura e gravação PNG usa libpng (1.6 com API simplificada). O editor Lua 1.6
permanece utilizável enquanto a nova implementação é migrada. Nenhuma arte
privada é incluída. O editor Lua permanece separado; o novo executável Win32 chama o núcleo C++ diretamente.

## Compilar e testar

Windows (Visual Studio 2022, ferramentas C++ e CMake). Instale libpng x64
com vcpkg; informe o caminho da toolchain de sua instalação:

```powershell
vcpkg install libpng:x64-windows
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Linux (instale g++, cmake e libpng-dev pelo gerenciador da distribuição):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Teste direto do núcleo de pintura, sem CMake nem libpng:

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Iengine/include -Iengine/third_party/krita engine/src/paint.cpp engine/tests/paint_test.cpp -o avatar_paint_test
./avatar_paint_test
```

## API e desenho não destrutivo

Cada identidade de peça contém catálogo, categoria e ID estável do arquivo.
A imagem base RGBA8 permanece imutável. As camadas são alocadas quando utilizadas:
desenho/estampa, textura, sombra e luz. Uma máscara opcional de cobertura de
material (0 = protegido, 255 = editável) limita onde a edição modifica as cores.
A composição preserva a transparência original e as bordas antialias; para
proteger linhas e cores fixas, o chamador precisa fornecer a máscara correta.

```cpp
#include "avatar/paint.hpp"

avatar::PaintEngine engine;
avatar::Image original(2000, 2000);
auto& shirt = engine.addPiece({"corpo_inteiro", 10, 1}, std::move(original));
auto& design = shirt.layer(avatar::Channel::Drawing);
avatar::Brush brush;
brush.color = {180, 40, 80, 255};
brush.size = 22;
design.paint({brush, {{500, 600, 0.5f}, {550, 650, 1.0f}}});
shirt.setWeave({{40,40,40,255}, 4, 0.4f, 1, avatar::Blend::Multiply});
auto preview = shirt.render();
```

A imagem acima é apenas ilustrativa: o aplicativo deverá carregar o PNG real
da peça antes de pintar. A API aceita imagens já decodificadas.

- Pressão modifica diâmetro e fluxo; entradas são interpoladas.
- Borracha não altera a base. Desfazer/refazer por camada conserva traços.
- A textura quadriculada básica tem cor, escala, intensidade e mesclagem
  independentes; é possível removê-la sem tocar no desenho.
- Sombra, luz e desenho têm opacidade, visibilidade e modo de mesclagem próprios.
- Normal, Multiplicar, Sobrepor, Luz Suave, Tela e Adicionar preservam os IDs 1–6.
- A composição final sobre tela RGBA8 é oferecida por compositeOver; o motor
  CharacterEngine implementa a ordem de peças original.

## Código do Krita 4.4.8

A base inicial reaproveita operações escalares de mesclagem do arquivo
[KoCompositeOpFunctions.h](https://github.com/KDE/krita/blob/ec5bae0dad3ccad0c398459126203a87d965c5e0/libs/pigment/compositeops/KoCompositeOpFunctions.h)
do Krita 4.4.8, commit ec5bae0dad3ccad0c398459126203a87d965c5e0.
As funções Multiply, Screen, Addition, Overlay/HardLight e SoftLight foram
adaptadas para float normalizado e não dependem das classes de cor ou do Qt.
O aviso de copyright e a licença LGPL-2.1-or-later estão em
third_party/krita/blend.hpp e third_party/krita/COPYING.LIB.
Ao distribuir binários, respeite os requisitos da LGPL, inclusive os requisitos
de relink quando usar a biblioteca estática. Não se trata de uma licença geral
nova para o restante do projeto nem para suas artes.

O brush engine inteiro do Krita não foi integrado: kritalibbrush depende de
kritaimage e de Qt5, e kritapigment também depende de outros módulos KDE.
O pincel desta etapa é uma implementação própria, de referência CPU. Este
isolamento permite avaliar os próximos componentes do Krita separadamente.

## Motor de avatares (etapa 2)

O target avatar_character acrescenta o catálogo, seleção, recoloração, conexão
com a pintura e entrada/saída PNG. Não precisa de assets de demonstração.
Aponte para a raiz extraída do projeto (a pasta que contém assets/). O núcleo
reconhece os dois modos e as 14 categorias com os caminhos da versão Lua.

- PNGs são ordenados por nome como na versão 1.6. O ordinal de seleção é
  compatível com a lista antiga; a identidade interna da pintura usa o nome
  estável do arquivo + modo + categoria durante a sessão.
- Seleções padrão e exclusão mútua de cabelos e roupas são preservadas.
- Composição 2000 × 2000 e exportação RGBA8 transparente (fundo opcional).
- Paleta independente por catálogo, incluindo superior, inferior e calçados.
- Classificação de material portada do shader Lua/GLSL, incluindo CMY,
  antialias de tinta, dobra dos shorts e proteção de estampas vermelhas e
  metais da roupa inteira. A cobertura limita a pintura às regiões de cor.
- Pinturas por peça sobrevivem a trocas de modo, seleção e paleta sem alterar
  a arte original. Prévia original e comparação sem efeitos são independentes.
- Cache descarta originais não editados quando saem da seleção. Peças acessadas
  para edição permanecem na memória durante a sessão.

Exemplo:

```cpp
#include "avatar/character.hpp"

avatar::CharacterEngine engine("C:/Avatar");
engine.switchMode(avatar::Mode::WholeBody);
// Supõe que exista uma peça na categoria roupa completa:
engine.select(avatar::Category::Outfit, 1);
auto& shirt = engine.edit(avatar::Category::Outfit);
shirt.layer(avatar::Channel::Drawing).paint({
    avatar::Brush{{180,40,80,255}, 22, .2f, .8f, false, true},
    {{500,600,.5f},{550,650,1.f}}
});
engine.exportPng("C:/Avatar/avatar.png");
```

O executável de teste avatar_render exporta a seleção padrão do catálogo,
sem interface gráfica. Use --raw para obter a arte sem recoloração:

```powershell
.\build\Release\avatar_render.exe . Retrato avatar.png
.\build\Release\avatar_render.exe . corpo_inteiro avatar_raw.png --raw
```

No Linux, use ./build/avatar_render com os mesmos argumentos.
O destino deve ser uma pasta existente. O CLI informa se o corpo privado
estiver ausente e não cria uma exportação vazia. O carregamento é sob demanda.

## Acabamentos e íris (etapa 3)

O código de shaders/paint.glsl e os limites dos catálogos em main.lua foram
portados para funções C++ em iris.cpp e effects.cpp, sem dependência de Lua
ou OpenGL. O cálculo utiliza os pixels e a silhueta originais (não mapas de
normais). O núcleo oferece:

- Luz e sombra 2D suave ou cel shading, recorte de luz, direção, largura,
  intensidade, temperatura e sombras projetadas de cabelo e roupas.
- Seis texturas de roupas/calçados/acessórios e três opções de pele e cabelo.
- Contornos originais, personalizados ou derivados da cor do material;
  olhos/boca podem ser incluídos separadamente. Sombra automática da mandíbula
  permanece desativada; estampas vermelhas e metais protegidos mantêm a cor.
- Rubor com intensidade/dispersão, sardas com tamanho/opacidade/semente.
- 38 modelos de íris exibíveis e o ID 7 legado (coração), incluindo pupilas,
  brilho, heterocromia e estilos independentes. irisPreview renderiza uma
  miniatura circular usando a mesma função do personagem.
- Efeitos globais e olhos independentes por catálogo; acabamento (textura,
  escala, opacidade, sombra, luz de recorte e contorno) por peça selecionada.

Exemplo de controle direto do núcleo:

```cpp
avatar::CharacterEngine engine("C:/Avatar");
engine.switchMode(avatar::Mode::WholeBody);
engine.effects().strength = .7f;
engine.effects().cel = .25f;
engine.effects().castStrength = .6f;
engine.effects().angle = 315;
engine.effects().gloss = .4f;
engine.eyes().style = 3;
engine.eyes().heterochromia = true;
engine.eyes().rightStyle = 9;
engine.palette().irisRight = {150,90,220,255};
// Requer roupa completa selecionada e instalada:
engine.finish(avatar::Category::Outfit).textureStyle = 2;
engine.finish(avatar::Category::Outfit).textureAmount = .6f;
engine.exportPng("C:/Avatar/avatar.png");
```

Comparação sem efeitos desativa os acabamentos automáticos e pintura,
preservando paleta e estilos de íris. A prévia original também desativa
recoloração. Os parâmetros são limitados aos intervalos válidos no cálculo;
valores não finitos são rejeitados. O núcleo mantém o shader Lua original
como referência. A geração de sardas usa uma semente determinística C++;
a distribuição exata difere do gerador aleatório LÖVE. As camadas novas de
pintura são compostas após os acabamentos automáticos, preservando sua edição.

## Sorteio, pincel incremental e projetos (etapa 4)

As 18 cores de pele, as seis faixas balanceadas e as 16 paletas coordenadas de
skin_palette.lua/outfit_palette.lua são utilizadas pelo código C++.
randomize() sorteia peças e cores, conserva as exclusões mútuas e retorna o
nome da família de cor e a faixa de pele (1–6). Cada faixa ocorre uma vez
por ciclo, sem repetição na fronteira de ciclos, independentemente por
catálogo. randomColors() sorteia somente cores coordenadas, sem mudar pele,
peças, fundo ou efeitos. seedRandom() permite testes reproduzíveis.
O gerador aleatório C++ produz outra sequência que o LÖVE.

A API de pintura agora permite prévia contínua de um traço: beginStroke,
appendPoint, endStroke e cancelStroke. Cada traço confirmado é uma unidade
de desfazer/refazer. O parâmetro blur fornece uma dissolução de bordas
não destrutiva em nove amostras, inspirado no filtro existente do Lua.
O pincel continua sendo o rasterizador próprio; o brush engine completo
do Krita ainda não foi integrado.

```cpp
avatar::CharacterEngine engine("C:/Avatar");
engine.seedRandom(42);
auto result = engine.randomize();
// Requer uma roupa selecionada:
auto& layer = engine.edit(avatar::Category::Outfit).layer(avatar::Channel::Drawing);
avatar::Brush brush;
brush.color = {180,40,80,255};
layer.beginStroke(brush, {500,600,.5f});
layer.appendPoint({550,650,1.f});
layer.endStroke();
engine.saveProject("C:/Avatar/personagem.avatar");
auto report = engine.loadProject("C:/Avatar/personagem.avatar");
```

### Formato nativo e migração

O formato textual .avatar (avatar-native-3, 4 com preenchimento ou 5 com traços restritos, leitura 1–5) guarda ambos os catálogos,
peças selecionadas pelo nome estável do arquivo, paletas, olhos, efeitos,
ajustes de acabamento, texturas procedurais, pontas e estampas importadas e camadas/traços editáveis,
inclusive de peças não selecionadas. Não inclui os PNGs do catálogo privado. O arquivo referencia o catálogo
instalado e incorpora apenas os PNGs de ponta/estampa efetivamente utilizados
(convertidos para pixels RGBA). Não guarda o histórico de redo nem o
estado do gerador de sorteio. É necessário confirmar/cancelar um traço ativo
antes de salvar. O arquivo só é substituído após gravar o temporário.

loadProject também aceita o TXT da versão Lua 1.6 (format=15) e os IDs
antigos de íris. Converte seleção por ordinal do catálogo existente,
cores, efeitos, configurações por peça e traços de sombra/luz, incluindo
cor, opacidade, modo de mesclagem, dissolução e borracha. O TXT contém apenas
um catálogo; o outro começa em padrão. Referências antigas ausentes
produzem avisos. O arquivo nativo rejeita referências ausentes em vez de
substituir silenciosamente a peça. A restauração é transacional e invalida
referências a camadas anteriormente obtidas pela API. O formato nativo não
é lido pelo aplicativo Lua.

É possível testar a importação sem GUI via CLI:

```powershell
.\build\Release\avatar_render.exe . Retrato resultado.png --project personagem.avatar
.\build\Release\avatar_render.exe . corpo_inteiro resultado.png --project ultimo.txt
```

O modo informado ao CLI escolhe qual catálogo exportar após restaurar o
projeto. O TXT legado guarda um ordinal, não a identidade original do arquivo;
o catálogo deve manter a mesma ordem para equivalência. O pincel e a máscara
antiga de 1024 px são reprocessados pelo rasterizador C++ em resolução nativa:
o resultado é editável, mas não necessariamente idêntico pixel a pixel.

## Otimização de renderização (etapa 5)

O renderizador CPU usa o retângulo alfa de cada peça para recolorir e
compor apenas a área ocupada. Coordenadas UV, sombras projetadas e as
máscaras de material ainda se referem ao PNG de tamanho original.
As máscaras de pintura só são criadas quando uma peça começa a ser editada.

Cache em três níveis:

- Material recolorido/efeitos automáticos por peça, com dependências de sua
  paleta, olhos, acabamento e silhuetas que projetam sombras. Trocar a
  cor de uma roupa não recalcula o rosto ou cabelo.
- Pintura aplicada sobre o material, invalidada por revisões de traços,
  undo, redo, opacidade, visibilidade, mesclagem, dissolução ou textura.
  A pintura recalcula somente a região afetada de cada camada.
- Quadro final reutilizado quando seleção, configurações e revisões
  não mudaram.

O cache de peças recortadas usa LRU e tem limite padrão de 64 MiB,
configurável por setRenderCacheBudget(bytes). O cache final usa
adicionalmente um quadro RGBA8 (cerca de 15,3 MiB para 2000 × 2000).
Definir o limite como zero desativa ambos os caches; clearRenderCache()
limpa sem alterar projeto. renderStats() expõe hits, misses, evicções
e os bytes retidos pelos caches, sem incluir originais nem rasters de
pintura. Referências mutáveis à paleta e aos efeitos são comparadas
por valor, sem depender de o chamador emitir notificações.

### Teste de desempenho

avatar_benchmark cria um catálogo **sintético** de sete PNGs 2000 × 2000
em uma pasta temporária, testa renderização fria, quadro idêntico,
recoloração de uma roupa e pincel em tempo real. Exemplo de execução:
./build/avatar_benchmark (Linux) ou .\build\Release\avatar_benchmark.exe (Windows).

Medições nesta máquina Linux, GCC 14, -O2 (quatro quadros por cenário,
exceto renderização fria):

| Cenário | 0.4.0 | 0.5.0 |
|---|---:|---:|
| Frio | 2005 ms | 1108 ms |
| Sem alteração | 1265 ms | 1,45 ms |
| Alteração de uma cor da roupa | 1275 ms | 219 ms |
| Pincel ativo | 1283 ms | 21 ms |

Os valores são ilustrativos, não garantias de desempenho em outras máquinas
ou com o acervo privado. A renderização CPU de mudanças na paleta ainda pode
ser lenta. O teste de cache verifica equivalência do resultado com/sem
cache, recortes, invalidadores, efeitos, troca de catálogo e limite de memória.

## Pincéis avançados (etapa 6)

O motor CPU agora oferece pontas circulares, elípticas, quadradas e losangos,
com proporção, rotação, suavidade de borda e espaçamento entre carimbos.
A pressão da caneta tem curvas linear, suave e firme, com influência
independente sobre tamanho e fluxo. A distribuição do grão é determinística
e fixa às coordenadas da arte (não depende da ordem de renderização).
Há texturas de grão, giz e tecido geradas por código, com intensidade e
semente ajustáveis. A máscara de material continua protegendo os pixels
fora da roupa e as regiões reservadas. O pincel mantém a compatibilidade
visual dos parâmetros padrão e pode ser usado nas quatro camadas.

brushPresets() fornece nove presets com IDs estáveis: ink, soft, airbrush,
flat, square, diamond, chalk, fabric e eraser. Exemplo:

```cpp
auto brush = avatar::makeBrushPreset("fabric", {30,60,100,255});
brush.textureSeed = 42;
brush.size = 24;
brush.textureAmount = .5f;
auto& layer = engine.edit(avatar::Category::Outfit).layer(avatar::Channel::Drawing);
layer.beginStroke(brush, {500,600,.4f});
layer.appendPoint({560,645,.9f});
layer.endStroke();
```

A etapa 6 introduziu o formato avatar-native-2 com os parâmetros por traço.
O leitor atual aceita as versões 1 e 2 e TXT Lua com os padrões anteriores.
Os presets procedurais continuam editáveis. O espaçamento
é interpolado por segmento de entrada e depende da amostragem dos pontos.
O rasterizador de pontas e grão é próprio, separado do código de composição
adaptado do Krita 4.4.8.

## Pontas PNG, estampas e memória (etapa 7)

loadImageBrush(path, mode, color), em avatar/png.hpp, importa um PNG de até
512 × 512 pixels. makeImageBrush permite também criar a ponta diretamente
a partir de um Image RGBA8. Três modos de uso:

- AlphaMask: usa a transparência original como máscara da cor do pincel.
- LuminanceMask: preto desenha, branco não desenha; tons intermediários
  e transparência controlam a cobertura.
- ColorStamp: mantém cores e transparência originais, ideal para estampas,
  emblemas e desenhos sobre roupas; pressão desativada por padrão.

A proporção original da imagem é preservada; tamanho (1–2000 px), rotação,
aspecto, fluxo, opacidade da cor e mesclagem são ajustáveis. A transformação
usa amostragem bilinear em alfa pré-multiplicado para evitar contorno colorido
em bordas transparentes. A suavidade segue o alfa da própria imagem, não a
suavidade procedural do pincel. Os carimbos participam da mesma máscara de
material, histórico de pintura, efeitos, cache e exportação PNG.

```cpp
#include "avatar/png.hpp"
// A roupa deve estar selecionada no motor de personagens.
auto stamp = avatar::loadImageBrush("C:/Avatar/estampa.png",
                                    avatar::ImageBrushMode::ColorStamp);
stamp.size = 240;
stamp.rotation = 15;
auto& layer = engine.edit(avatar::Category::Outfit).layer(avatar::Channel::Drawing);
layer.paint({stamp, {{850,950,1}}});
// Um ponto coloca uma única estampa; undo/redo atuam sobre o traço.
engine.saveProject("C:/Avatar/personagem.avatar");
```

O formato avatar-native-3 incorpora os pixels usados em traços, sem depender
do caminho original do PNG. Cópias de uma mesma ponta compartilham uma imagem
imutável em memória e um único registro no arquivo. O limite total existente
de 32 MiB para projetos continua valendo; imagens são armazenadas em hexadecimal
RGBA (não comprimidas). O leitor valida tamanho, IDs e referências antes de
restaurar o projeto. Arquivos de formato 3 não abrem nas versões 0.4–0.6.
As versões 1, 2 e TXT Lua continuam sendo aceitas.

Na etapa 7, camadas vazias passaram a alocar o raster apenas no primeiro
traço ou acesso explícito. A etapa 8 substitui esse raster integral por
blocos esparsos; consulte a descrição abaixo.

Limitações: as estampas são traços raster ordenados, não objetos vetoriais
movíveis após a confirmação. Podem ser desfeitas/refeitas e editadas por
novos traços. Não há importador ABR, pacotes .bundle ou presets nativos
do Krita. A implementação de pontas de imagem é própria.

## Raster de pintura esparso (etapa 8)

O raster de cada camada foi substituído por blocos de 64 × 64 pixels RGBA8
(16 KiB por bloco). Uma camada vazia não reserva pixels. O motor cria
somente os blocos que recebem pixels não nulos, mantendo a mesma composição
e arredondamento dos traços da versão 0.7.0. Eraser libera automaticamente
um bloco quando todos os pixels zeram; os blocos necessários são restaurados
por undo/redo. A etapa 9 acrescenta cache incremental ao histórico.

O renderizador aplica os blocos existentes diretamente sobre o material
recolorido, sem construir uma imagem integral da camada. Em camadas sem
dissolução, ignora inclusive os espaços entre traços distantes. A dissolução
continua amostrando os vizinhos em coordenadas da tela, inclusive através de
limites de blocos, e percorre o retângulo afetado expandido.

API:
- allocatedTileCount(): número de blocos com pixels armazenados.
- allocatedRasterBytes(): bytes dos pixels dos blocos mais a eventual
  imagem integral de compatibilidade; não inclui metadados, catálogo ou cache.
- pixelAt(x,y): leitura pontual sem criar a imagem integral.
- raster(): acesso legado ao Image completo, materializado apenas se
  solicitado explicitamente; permanece atualizado após alterações da camada.
  Evite essa função no caminho de renderização em tempo real.

Para uma camada de 2000 × 2000, números derivados do armazenamento de pixels
(e verificados no teste de blocos):

| Região pintada | 0.7.0 | 0.8.0 |
|---|---:|---:|
| Um bloco | 15,26 MiB | 16 KiB |
| Dois blocos | 15,26 MiB | 32 KiB |
| Toda a camada desfeita, sem chamada raster() | 15,26 MiB | 0 KiB |

O ganho depende da área pintada; o armazenamento de uma camada muito cheia
pode superar ligeiramente o raster antigo por causa dos blocos de borda e
metadados. Cópias compartilham blocos até que um deles seja alterado
(copy-on-write). O contador lógico de bytes por camada não desconta
compartilhamento. Não houve alteração no formato de projeto avatar-native-3;
os blocos são reconstruídos a partir dos traços armazenados.

## Histórico incremental de pintura (etapa 9)

Cada traço captura referências aos blocos realmente modificados antes e depois
da operação. O copy-on-write preserva os pixels anteriores sem duplicar a camada
inteira. Desfazer, refazer e cancelar um traço em andamento trocam apenas os
blocos afetados quando a diferença está disponível. A imagem de compatibilidade
raster(), se materializada pelo chamador, atualiza apenas esses blocos.

- setHistoryCacheBudget(bytes): limite lógico por camada, padrão 4 MiB.
  Zero desativa o cache, mas não desativa undo/redo.
- historyCacheBytes(): custo conservador das diferenças, contando dois blocos
  por bloco alterado (mesmo se vazios ou compartilhados) e seus registros.
- historyStats(): contadores de undo, redo e cancelamento atendidos pelo cache
  ou pela reprodução dos traços.
- Operações antigas são removidas do cache quando o limite é atingido. Traços
  grandes demais ou alterações sem diferença disponível usam reprodução
  determinística, sem perda de histórico.
- Uma nova pintura após undo descarta a ramificação de redo; cancelar uma
  pintura em andamento conserva essa ramificação.

A soma de diferenças confirmadas e do traço ativo respeita o limite lógico
ao concluir cada operação de entrada. Durante o cálculo de um segmento pode
haver armazenamento temporário adicional de até outro limite do cache.
O limite é por camada, não global, e não inclui raster ativo, imagens de
compatibilidade, histórico de pontos, catálogo ou cache de renderização.
Mantêm-se os limites existentes de 600 traços e 12.000 pontos por camada.

O arquivo avatar-native-3 não mudou: as diferenças são caches temporários,
não dados de projeto. O histórico de traços restaurado continua editável;
o redo da sessão não é persistido. O teste avatar_history_test compara
pixel a pixel o caminho incremental com o cache desativado, incluindo
pincéis importados, borracha, cancelamento, bifurcação, evicção e fallback.
avatar_benchmark mede o custo de undo/redo separadamente da renderização.

## Processamento paralelo de efeitos (etapa 10)

O shader CPU de recoloração, classificação de materiais, íris, textura,
sombras, luz de recorte e contornos divide regiões grandes em grupos de 16
linhas. Os workers escrevem diretamente em posições independentes do mesmo
raster e da mesma máscara; os PNGs e as silhuetas de sombra permanecem
somente leitura. A ordem das peças e a composição final continuam
sequenciais conforme a arte original. Não há dependência de GPU ou Qt.

- setRenderWorkers(0): padrão automático, de 1 até 4 workers de CPU,
  limitado ao hardware detectado e ao tamanho da região.
- setRenderWorkers(1): força o caminho sequencial.
- setRenderWorkers(2–8): limita o paralelismo de regiões grandes ao número
  escolhido. Valores acima de 8 são rejeitados.
- Miniaturas e regiões abaixo de 131.072 pixels continuam sequenciais.
  O escalonador faz fallback ao chamador se a criação de threads falhar e
  propaga exceções do processamento após reunir os workers.
- recolor() e recolorRegion() também aceitam um argumento workers opcional.
  A criação da máscara editável usa a mesma configuração do motor.
- O ajuste de workers não altera a aparência, o formato de projeto ou
  invalidação de cache; é preservado ao restaurar um projeto na sessão.

O cálculo de sombras agora prepara deslocamentos de amostragem uma vez por
peça. Quando o efeito não está ativo, elimina leituras de silhueta e
operações redundantes (por exemplo, projeção sem intensidade ou cálculo
de sombra de borda no rosto protegido). Os mesmos valores de cor e
arredondamento são mantidos. O teste avatar_parallel_test compara pixels
e máscaras entre execução sequencial e paralela, também para regiões
recortadas, os dois catálogos e múltiplas categorias.

Para comparar a CPU sem e com paralelismo, execute avatar_benchmark 1 e
avatar_benchmark 4 (ou os respectivos executáveis .exe). O paralelismo não
garante aceleração em todos os computadores; há overhead de criação de
threads por região, e o aplicativo não usa um pool persistente. O motor
não deve ser mutado simultaneamente por chamadas externas durante render().

## Prévia em resolução reduzida e alvo de memória (etapa 11)

renderPreview(size) produz um quadro quadrado de 1 até canvasSize() pixels
de lado. É adequado durante mudanças de controles e navegação pelo catálogo:
calcula apenas as amostras nativas necessárias ao quadro reduzido, incluindo
recoloração, íris, textura, sombras projetadas, pintura, máscaras, dissolução,
sardas e composição. Nenhuma cópia integral de material é criada para
reduzir o resultado posteriormente. O arquivo de projeto e os traços
permanecem em coordenadas do canvas original.

```cpp
auto preview = engine.renderPreview(500);   // Canvas de 2000 px: 1/16 dos pixels
auto original = engine.render();            // Resolução nativa
engine.exportPng("personagem.png");          // Sempre resolução nativa
```

O método utiliza amostragem de vizinho mais próximo no centro de cada
pixel de prévia. É uma visualização rápida, não uma redução com antialias;
linhas muito finas e texturas podem desaparecer ou sofrer aliasing.
A seleção e as máscaras continuam na resolução original. Os caches
identificam a resolução, compartilhando a mesma capacidade (alternar
entre preview e exportação pode reconstruir materiais). O teste de
prévia compara diretamente cada amostra com o quadro integral,
inclusive com efeitos, máscaras, camadas, fundo e modo original.

### Controle de memória

O alvo lógico padrão é de 256 MiB, ajustável por setMemoryTarget(bytes).
Zero desativa esse alvo, mantendo os limites independentes já existentes.
memoryStats() separa bytes de PNGs decodificados, máscaras, rasters de
pintura (incluindo uma vista raster integral solicitada explicitamente),
cache do histórico, materiais/pintura processados e quadro retido.
estimatedBytes() soma as categorias e overTarget() indica excesso.

trimMemory() é chamado após renderização, restauração de projeto e mudança
de alvo. Descarta primeiro o quadro retido, depois os materiais em ordem LRU,
e por último a aceleração do histórico (priorizando peças não selecionadas).
As referências a peças editadas, os traços, imagens originais e blocos atuais
nunca são removidos para atender ao alvo; se os dados não descartáveis já
excedem o alvo, o indicador continua ativo. Um traço em andamento conserva
sua diferença de cancelamento e pode também ultrapassar o alvo.

O valor é uma estimativa conservadora dos buffers principais, não RAM real
ou limite rígido de processo. Não contabiliza arquivos PNG comprimidos,
ponteiros, estruturas de catálogo, vetores de pontos, imagens incorporadas
de pincéis, pilhas dos workers ou buffers temporários/quadros do chamador.
O cache de histórico contabiliza referências compartilhadas de forma
conservadora. O alvo não altera a qualidade da exportação; sob forte pressão
pode haver reconstrução de cache e undo mais lento. A configuração de execução
não é salva no .avatar, mas é preservada quando um projeto é restaurado
na mesma instância do motor.

## Primeira interface nativa Windows (etapa 12)

avatar_studio.exe é um executável GUI Win32 (C++20, GDI e controles do Windows),
com a área de trabalho escura, tela de avatar à esquerda e painel de controles
à direita, seguindo a organização do editor autoral Lua. O controlador
EditorSession é independente do sistema operacional e foi testado em Linux.

- Barra superior: selecionar pasta de artes, abrir/salvar .avatar, importar
  TXT legado, exportar PNG, alternar Retrato/Corpo inteiro, fundo e resolução
  de prévia (500, 1000 ou nativa).
- Peças: selecionar uma das 14 categorias e o PNG do catálogo; aplicar cores
  do material, sortear avatar/cores e comparar arte original e com efeitos.
- Efeitos: sombra suave/marcada, luz de recorte, sombra projetada, ângulo,
  volume, rubor, textura da peça e escolha por ID de íris.
- Pintura: escolher a peça em Peças, abrir Pintura, selecionar desenho,
  textura, sombra ou luz, pincel, cor, tamanho, fluxo e opacidade da camada;
  desenhar com o mouse na prévia, desfazer/refazer e importar estampa PNG.
  Os traços usam coordenadas nativas, ainda que a prévia seja menor.
- Aviso de alterações não salvas ao trocar pasta/projeto ou fechar.

Para compilar no Windows com Visual Studio 2022, CMake e vcpkg configurado:
```bat
set VCPKG_ROOT=C:\vcpkg
build-native.bat
build-native\Release\avatar_studio.exe .
```
O argumento opcional é o diretório do projeto que contém assets/. Sem arte
privada, o aplicativo abre com tela vazia; escolha Artes para apontar para o
acervo. O script instala libpng estático, compila Release x64 e roda os testes.
O workflow native-windows.yml prepara build e testes Windows e um artefato
do executável sem as artes privadas. A execução do workflow depende das
permissões e disponibilidade de GitHub Actions.

A etapa 12 é a primeira interface funcional, não substituição completa do editor
Lua. A etapa 13 acrescenta miniaturas, navegação e pressão inicial da caneta.
Ainda faltam ajustes de todas as opções de efeitos e tema nativo escuro completo.
A renderização é síncrona na thread da janela, com prévias agrupadas por
timer. O workflow Windows da etapa 12 compilou o executável e passou os testes;
interação visual e periféricos ainda precisam de validação em Windows real.

## Galeria, navegação e caneta (etapa 13)

- Galeria de seis miniaturas por página e destaque da peça selecionada.
  Usa PNGs reais do catálogo, recortando margens transparentes e preservando
  proporção. O filtro de miniatura usa cores ponderadas por alfa; pixels
  invisíveis não contaminam as bordas. O cache LRU mantém até 48 miniaturas
  (80 × 80 na interface), sem duplicar os PNGs originais em memória.
- Prévia da íris selecionada, calculada pelo shader C++ existente.
  Pressionar a miniatura avança para o próximo ID.
- Zoom de 100% até 800% com roda do mouse, ancorado no cursor.
  Arraste com botão central ou Espaço + botão esquerdo para movimentar;
  Enquadrar restaura a vista. O controlador conserva as coordenadas nativas
  para desenho independentemente de zoom ou deslocamento. A resolução de
  prévia permanece selecionável separadamente.
- Pincéis: suavidade, rotação, pressão habilitada/desabilitada, seis modos
  de mesclagem da camada, além dos parâmetros existentes.
- Caneta: WM_POINTERDOWN/UPDATE/UP e GetPointerPenInfo do Windows 10+
  encaminham a pressão normalizada de 0 a 1. Mouse mantém pressão 1;
  drivers que não fornecem eventos PT_PEN não terão sensibilidade à pressão.
  Cancelamento por perda de captura protege o histórico.
- Atalhos Ctrl+Z/Y, Ctrl+Shift+Z, Ctrl+S, Ctrl+O, Ctrl+0 e Esc no canvas.

As miniaturas são prévias dos PNGs originais, não variantes renderizadas com
a paleta atual. A primeira leitura de uma página decodifica os arquivos e
pode demorar; o cache é temporário e o controle de memória do motor não
inclui esses buffers pequenos da interface. Zoom e pan são estado de vista,
não modificam arquivos de projeto. O teste do controlador verifica âncora,
limite do zoom, realinhamento, transparência de miniaturas e persistência
dos modos de mesclagem. A ativação física da pressão depende de teste
com uma mesa digitalizadora e driver Windows Ink.

## Olhos e efeitos avançados (etapa 14)

- Aba Olhos independente: cinco miniaturas de formato (quando disponíveis no
  acervo), lista completa de PNGs, galeria paginada de 38 estilos de íris,
  cor de cada olho, heterocromia, pupila e brilho compartilhados.
- O ID legado 7 é preservado na leitura dos projetos, mas não aparece na
  galeria. Ao escolher uma íris em um olho fechado, o controlador seleciona
  o formato aberto 4 se disponível. Alterar a íris direita habilita a
  heterocromia; desabilitá-la não apaga o estilo e cor direita.
- Restaurar ajustes da íris preserva formato, roupas e demais configurações.
- Aba Efeitos dividida em luz e sombra, pele, textura/acabamento por peça
  selecionada e contornos. Inclui elevação, temperatura da luz, cores da
  sombra/rubor/contorno, sardas (incluindo variação de posição), escala de textura, intensidades individuais
  do acabamento, tolerância e aplicação do contorno aos olhos e boca.
- O controlador C++ testa miniaturas, validação dos intervalos, seleção de
  formato, independência da peça ativa e persistência da heterocromia.

## Pintura nativa e prévia adaptativa (etapa 15)

- A aba Pintura permite escolher diretamente a categoria e o canal. Três
  painéis organizam os pincéis, sua dinâmica e a camada ativa.
- Prévia do traço rasterizada pelo próprio núcleo, com pressão variável e
  dimensões limitadas à área da amostra. Não modifica o avatar.
- Os ajustes de cada preset são lembrados durante a sessão; cor é compartilhada.
  Ctrl+E alterna entre a borracha e o último pincel, também para PNG importado.
  Restaurar pincel recupera os parâmetros originais sem mudar a cor.
- Importação PNG em três modos existentes no motor: estampa colorida,
  máscara alfa e máscara de luminância. O último PNG continua disponível
  ao trocar de preset. A biblioteca de pincéis da sessão não é gravada como
  preferência global; os pincéis usados nos traços permanecem no projeto.
- Ajustes de espaçamento, proporção, rotação, curva de pressão, influência
  no tamanho e fluxo, textura e intensidade. Camada com visibilidade,
  desfoque, opacidade e mesclagem; camadas ocultas não recebem novos traços.
  Botões de histórico refletem a disponibilidade de undo/redo sem criar camadas.
- Prévia adaptativa opcional: enquanto um traço está ativo, limita a composição
  de tela a 500 px (ou resolução escolhida menor). Ao concluir/cancelar o
  traço, restaura a qualidade escolhida. A pintura e a exportação mantêm
  sempre a resolução do projeto. Não é execução assíncrona nem garantia de FPS.

## Entrada de caneta em lote e biblioteca de pincéis (etapa 16)

- Win32 recupera amostras agrupadas pelo Windows Ink com
  GetPointerPenInfoHistory e as envia em ordem cronológica ao núcleo.
  São consideradas somente amostras em contato; até 256 por mensagem,
  com fallback para a amostra atual se o histórico estiver indisponível.
- O rasterizador valida o lote antes de pintar, ignora duplicatas exatas
  consecutivas e mantém alterações de pressão mesmo sem deslocamento.
  Cada lote atualiza a revisão e ajusta o cache uma vez. Mantêm-se os
  limites existentes de 600 traços e 12.000 pontos por camada. O traço permanece
  uma operação de undo, com o mesmo resultado de amostras individuais.
- Preferências de pincéis independentes do arquivo de avatar: presets,
  cor compartilhada, último pincel, borracha e último PNG incorporado.
  Formato versionado .avbrush; leitura validada antes de substituir o
  estado, gravação por arquivo temporário. O PNG pode ser usado mesmo
  se o arquivo original for removido. Nenhuma mudança no formato .avatar.
- No Windows, as preferências são lidas no início e salvas ao fechar
  em %LOCALAPPDATA%/AvatarStudio/brushes.avbrush. Também é possível
  exportar/importar manualmente pelo painel Camada. Trocar a pasta de
  artes mantém os pincéis da sessão. Um arquivo local
  inválido não é sobrescrito automaticamente até importação válida.
- Testes sintéticos cobrem igualdade do raster entre entradas em lote
  e individuais, rejeição de lote inválido, undo/redo e roundtrip de
  preferências com PNG incorporado. A latência física ainda não foi medida.

## Ferramentas geométricas e conta-gotas (etapa 17)

- Seletor de ferramentas na aba Pintura: pincel livre, linha, retângulo,
  elipse, estampa única e conta-gotas. Linha e formas são contornos
  pintados pelo pincel selecionado, não objetos vetoriais editáveis nem
  preenchimentos. Elipse é aproximada por 24–512 segmentos.
- Durante o arraste, o controlador mantém somente a geometria temporária;
  Win32 desenha uma guia pontilhada sobre a prévia, sem rasterizar ou
  modificar o projeto. Ao soltar, o núcleo cria um único traço
  descritivo, com pressão constante, sujeito à máscara da peça e
  aos ajustes do pincel/camada. Esc ou cancelamento de captura descarta
  a guia sem tocar no histórico.
- A estampa única aplica uma só marca no ponto de soltura, inclusive
  PNG importado. Conta-gotas amostra a composição na resolução de prévia
  atual, ignora pixels transparentes e adota a cor RGB opaca no pincel.
  Não altera as cores da peça nem o documento.
- Formas e estampas usam o mesmo formato de traço .avatar existente.
  Testes de raster, cancelamento, undo/redo, eventos em lote e reabertura
  verificam a continuidade do projeto.

## Balde de preenchimento (etapa 18)

- Ferramenta Balde na aba Pintura, com painel próprio: cor compartilhada
  com o pincel, tolerância RGBA de 0 a 255 (maior diferença por canal),
  opacidade, área conectada por quatro vizinhos ou todos os pixels
  semelhantes e opção de apagar a tinta do canal.
- Busca por segmentos horizontais, com máscara editável e alfa do PNG
  original: preserva transparência e áreas protegidas. A referência
  combina os materiais do PNG original com a pintura do canal ativo
  (ignorando opacidade/mesclagem/desfoque e demais canais). Uma linha
  pintada nesse canal pode servir de fronteira. Ajustes globais da paleta
  e iluminação não alteram a região escolhida.
- Segmentos exatos são gravados como uma única operação de histórico,
  usando a mesma rasterização em tiles e undo/redo com cache ou replay.
  A mudança de paleta não recalcula a área. Limites: 65.536 segmentos
  por preenchimento, 262.144 por camada, além do limite de 600 operações
  e 12.000 pontos dos traços de pincel. Regiões excessivamente
  fragmentadas são rejeitadas antes de pintar.
- Arquivo .avatar passa a avatar-native-4 somente se tiver operações de
  preenchimento, podendo misturá-las com traços e PNGs incorporados.
  Projetos sem preenchimento continuam no formato 3; leitor aceita 1–4
  e o TXT legado. Versões antigas não abrem arquivos formato 4.
- Testes comparam a busca em segmentos com BFS de referência em mapas
  aleatórios, validam máscara, tolerância, fronteiras, histórico,
  opacidade/remoção e reabertura de projeto misto. O balde ainda faz o
  preenchimento síncrono; desempenho e interação no Windows precisam
  ser medidos com artes reais.

## Seleção de áreas e pintura restrita (etapa 19)

- Seleção retangular por arraste e varinha mágica por material/canal
  ativo, com tolerância e escolha de regiões conectadas (os mesmos
  parâmetros do balde). Combinação: substituir, adicionar, subtrair
  e interseção. Selecionar tudo, inverter e desmarcar (Ctrl+D).
- Seleção temporária, independente do documento; contorno pontilhado azul
  sobre a prévia Win32 e contador de pixels. A seleção persiste entre
  canais e ferramentas, mas é desmarcada ao trocar peça, categoria,
  modo, projeto ou ao sortear avatar. A seleção vazia bloqueia pintura;
  desmarcar restaura pintura livre. Retângulo abrange o canvas, e a
  composição continua protegendo a máscara original de cada peça.
- Pincel, borracha, formas e estampas são recortados por segmentos
  horizontais durante a rasterização, inclusive na reconstrução do
  histórico. O balde intersecta a seleção antes da busca, impedindo
  atravessar regiões não selecionadas. As máscaras são imutáveis e
  compartilhadas entre traços, não uma cópia integral por operação.
- Projetos com traços recortados usam avatar-native-5; máscaras são
  incorporadas uma vez por objeto, compartilhadas na leitura. Formatos
  1–4 continuam legíveis, e salvar sem traços recortados mantém 3/4.
  Limites: 65.536 segmentos por seleção, 262.144 segmentos de máscaras
  distintas por histórico de camada, 64 MiB para máscaras incorporadas.
  A seleção de interface não é persistida; somente os recortes necessários
  para reproduzir o desenho. Versões anteriores não leem o formato 5.
- Testes de operações booleanas com máscaras aleatórias, clip de traços
  e borracha, varinha, balde e replay, além de reabertura de projeto com
  pincéis, estampas, seleção compartilhada e preenchimento.

## Laço e transformação raster (etapa 20)

- Ferramenta Laço: captura do caminho livre com mouse ou caneta,
  preenchimento par/ímpar por linhas de varredura e as mesmas quatro
  operações booleanas. O caminho tem até 4.096 amostras (reduzidas
  progressivamente em traçados longos).
- Mover seleção: arraste a partir de um pixel selecionado. Painel
  Transformar aplica rotação de -180° a 180° e escala independente de
  10–400% em torno do centro dos limites da seleção. O contorno dos
  limites é exibido antes de confirmar; os pixels mudam ao soltar
  o arraste ou ao pressionar Aplicar.
- Transformação afim por amostragem inversa de vizinho mais próximo.
  Copia apenas os pixels selecionados do canal ativo antes de limpar
  a origem; preserva pintura fora da origem, compondo sobre o destino.
  A seleção acompanha a operação. O original e os demais canais da
  peça não mudam. A composição ainda respeita a máscara da peça;
  os pixels fora do canvas são descartados. Não há edição vetorial,
  interpolação suave ou prévia dos pixels transformados em tempo real.
- A operação entra no histórico do canal como um único passo, com
  undo/redo por diferenças de tiles ou replay. Desfazer/refazer não
  altera a seleção temporária de interface. Limite de 16 megapixels
  no retângulo de origem e 65.536 segmentos na máscara de destino.
- Projetos com transformações usam avatar-native-6 e registram parâmetros
  e referência à máscara, sem duplicar uma imagem raster no arquivo.
  Leitura dos formatos 1–6; sem transformação, conserva a regra 3–5.
  Versões anteriores não leem o formato 6.
- Testes sintéticos cobrem laço côncavo, deslocamento com sobreposição,
  rotação, escala, recorte, transparência, histórico e reabertura v6
  com traços, estampas e preenchimentos das versões anteriores.

## Transformação interativa e interpolação (etapa 21)

- Interpolação selecionável: vizinho mais próximo (pixel) ou bilinear
  (suave, padrão da interface). A interpolação usa RGB ponderado por
  alfa, amostrando apenas os pixels selecionados; pixels fora da seleção
  são transparentes, e o suporte da máscara acompanha as bordas suaves.
  Translações inteiras conservam pixels e deslocam segmentos diretamente.
- O painel Transformar mostra quatro controles de escala e um controle
  de rotação no canvas. Escala em torno do centro, inclusive com rotação
  já definida. Arrastar dentro da seleção move a pintura; soltar aplica
  os gestos como uma operação de histórico. Ajustes dos sliders são
  aplicados somente pelo botão Aplicar. Esc cancela a prévia.
- Prévia com composição real do avatar (material, efeitos e canais):
  substituição síncrona e temporária do raster do canal, compartilhando
  tiles por copy-on-write. O raster e limites originais são restaurados
  mesmo se a composição falhar; revisões do cache são invalidadas.
  Não cria traços, não marca o projeto alterado e preserva redo.
  A qualidade adaptativa reduz a composição a até 500 px durante a
  prévia, voltando à resolução escolhida ao concluir/cancelar.
  Transformações ainda rasterizam na resolução nativa; grandes seleções
  podem ter latência, e uma máscara excessivamente fragmentada pode
  limitar a prévia. Não foi medido o desempenho em hardware Windows.
- O formato avatar-native-7 acrescenta o modo de interpolação às operações
  bilineares. Os formatos 1–6 continuam legíveis; transformações antigas
  mantêm o vizinho mais próximo. Sem bilinear, preserva-se o formato
  anterior apropriado. Versões anteriores não leem o formato 7.
- Testes de cor e transparência, suporte da máscara, histórico e redo,
  restauração em exceção, geometria das alças, equivalência entre
  prévia e confirmação, cancelamento e reabertura de projeto misto v7.

## Refinamento de seleção e área de transferência (etapa 22)

- Painel Refinar / copiar com raio em pixels nativos (1–32). Expandir
  e contrair usam morfologia circular sobre os segmentos de seleção,
  recortados pelo canvas; para contração, o exterior é não selecionado.
  Suavizar regulariza o contorno com abertura seguida de fechamento,
  removendo saliências e preenchendo pequenas falhas. A máscara permanece
  binária: não é difusão de alfa (feather). Refinar não altera a pintura
  nem marca o projeto como modificado.
- Ctrl+C copia exclusivamente a pintura já aplicada no canal ativo,
  dentro da seleção; sem seleção, copia toda a pintura do canal.
  Uma cópia vazia não substitui a anterior. O recorte usa os limites
  dos pixels não transparentes, respeita os furos da seleção e mantém
  RGBA. A imagem imutável é compartilhada; mudanças na origem não
  alteram o que foi copiado. Não copia o material PNG, efeitos ou a
  composição final.
- Ctrl+V cola nas coordenadas originais do canvas, independentemente da
  seleção anterior do destino, inclusive entre canais, peças e catálogos.
  O resultado é limitado pelo canvas e pela máscara do material na
  composição. A região retangular colada vira a seleção atual e a
  interface abre Transformar para mover, escalar ou rotacionar.
  Uma colagem é um único passo no histórico do destino; a origem
  permanece intacta. A área de transferência é interna à sessão,
  não é um clipboard de imagens do Windows e não é salva por si só.
- Formato avatar-native-8 acrescenta operações de colagem que referenciam
  recortes PNG RGBA sem perdas, incorporados em hexadecimal uma vez por
  imagem compartilhada. Leitura dos formatos 1–8, sem alterar os
  resultados de operações antigas. Sem colagens, mantém-se a versão
  mínima compatível usada pelas operações existentes.
- Limites: 4.194.304 pixels por recorte (16 MiB RGBA), 64 MiB de recortes
  distintos por camada e 128 MiB de recortes decodificados por projeto;
  os 32 MiB do arquivo de projeto continuam valendo. Projetos com muita
  pintura copiada podem atingir esse limite ao salvar. As estatísticas
  de memória da pintura incluem os recortes do histórico (estimativa
  conservadora quando há compartilhamento entre camadas).
- Testes com referência por pixel para morfologia circular em máscaras
  aleatórias, transparência, recorte, composição protegida, undo/redo,
  cópia independente da origem, transferência entre canais/peças,
  PNG em memória e reabertura v8 incluindo rejeição de referência inválida.

## Seleção por alfa, feather e recorte (etapa 23)

- Seleções binárias continuam armazenadas como segmentos; máscaras suaves
  armazenam cobertura de 1 a 255 apenas nos pixels presentes, e índices
  por segmento. Selecionar alfa usa a transparência real da pintura
  do canal ativo, não do material PNG. A ausência de pintura gera
  uma seleção vazia. Feather aplica média separável em janela quadrada
  de raio 1–32 px, considerando o exterior transparente.
- Combinação de máscaras suaves: máxima (adicionar), mínima (interseção),
  subtração limitada a zero e complemento da cobertura (inverter).
  Expandir, contrair e suavizar contornos continuam geométricos,
  convertendo o suporte não nulo em máscara binária; reaplique feather
  quando desejar cobertura gradual depois de uma operação geométrica.
- Pincel e borracha multiplicam a cobertura por dab; o balde resolve
  a região pelo suporte não nulo e aplica a cobertura a cada pixel.
  Copiar multiplica o alfa da pintura pela cobertura. Transformação
  separa a parte selecionada da origem, preserva a fração restante e
  compõe a parte movida sobre o destino. Máscaras suaves usam a mesma
  amostragem escolhida na transformação. Seleções binárias antigas
  mantêm a regra anterior, inclusive em transformações bilineares.
- Painel Alfa / recorte com selecionar alfa, raio de feather, recortar
  (Ctrl+X) e excluir (Del). Exigem seleção explícita para retirar pintura;
  sem seleção, não apagam o canal. Recortar primeiro captura a parte
  selecionada no clipboard interno, só então a remove; excluir não
  altera o clipboard. Ambas são operações individuais de undo/redo
  no canal atual. Sobreposição azul indica cobertura na prévia
  (não é exportada).
- Formato avatar-native-9 incorpora dados de cobertura por máscara
  compartilhada (RLE ou hexadecimal bruto, conforme o tamanho),
  referência de seleção para preenchimento suave e operação de apagar
  seleção. Leitura dos formatos 1–9; sem operações novas, mantém
  a versão compatível anterior. Limites: 4.194.304 pixels para máscara
  suave, 32 MiB de cobertura por camada, 64 MiB de máscaras decodificadas
  por projeto, 32 MiB por arquivo. Estatísticas da pintura incluem
  cobertura no histórico, inclusive redo.
- Testes sintéticos cobrem referência por pixel para feather, operações
  booleanas ponderadas, alfa do canal, recorte proporcional, preenchimento,
  transformação, histórico e reabertura v9 junto de recortes PNG e
  formatos anteriores; rejeitam cobertura de tamanho inválido.

## Etapa 24 — Guias, estabilização e simetria
- Painel Win32 **Guias / simetria**: grade magnética de 4–256 pixels,
  guias horizontal, vertical e quantização angular em 45 graus, estabilização
  ajustável de 0–100 e dois eixos de espelhamento independentes e deslocáveis.
  A grade pode ser aplicada também às formas; as guias direcionais afetam
  pincel livre e linha. Grade e eixos são sobreposições de tela, não exportadas.
- O filtro causal suaviza posição e pressão de amostras consecutivas, inclusive
  lotes de caneta; ao finalizar, alcança o último ponto guiado. As configurações
  são de sessão, e os pontos corrigidos ficam gravados na história.
- O motor reflete cada carimbo, incluindo a orientação do pincel PNG, até quatro
  instâncias; seleção e composição operam nas coordenadas de destino. Carimbos
  exatamente sobre um eixo não são duplicados. Texturas continuam ancoradas
  à tela e carimbos próximos ao eixo podem se sobrepor. A simetria atua sobre
  pincéis, borracha, formas e estampas, não sobre preenchimento ou seleção.
- Histórico único por traço e limites afetados abrangem os reflexos. O formato
  avatar-native-10 registra os eixos de cada traço simétrico e mantém leitura
  dos formatos anteriores; salva a menor versão suficiente.
- A prévia raster dos traços livres já inclui os reflexos; a prévia de contorno
  geométrica mostra a forma principal e os reflexos são pintados ao concluir.

## Etapa 25 — Gradientes e padrões de materiais

- Ferramenta **Gradiente / padrão** no painel Win32 de pintura. Arrastar define
  origem, direção e comprimento; para padrões, o comprimento define a escala
  (mínimo de 4 px). O painel oferece amostra, duas cores RGBA, inversão das
  cores, opacidade e importação de PNG de até 512 × 512 px.
- Gradientes lineares e radiais, listras, xadrez, pontos e repetição de PNG
  com interpolação bilinear periódica e alfa pré-multiplicado. O PNG preserva
  as cores e proporção do motivo, não depende do arquivo após a importação.
- A pintura funciona nos canais de desenho, textura, sombra e luz.
  O motor gera e reutiliza a máscara binária das regiões editáveis da peça;
  intersecta com a seleção ativa (incluindo feather) sem aplicar duas vezes o
  alfa original da peça. Todas as operações permanecem no histórico e usam o
  compositor existente, preservando os PNGs originais.
- Formato avatar-native-11 grava parâmetros, máscara e referência ao PNG
  incorporado; versões 1–10 continuam legíveis. Sem a operação nova, grava
  a menor versão necessária. Limite de área por operação: 16.777.216 pixels;
  máscaras usam os limites existentes de fragmentação e cobertura.
- Prévia da amostra no painel; no canvas, o arraste exibe uma linha de direção.
  O material completo aparece ao soltar. O padrão não usa a simetria de
  pincéis, e seus parâmetros não têm edição posterior direta na interface;
  pode-se desfazer a aplicação e refazê-la com outras opções.

## Etapa 26 — Prévia direta e edição de materiais

- Prévia do gradiente ou padrão durante o arraste. O compositor amostra a
  operação virtual nas coordenadas nativas, com alfa, seleção gradual,
  máscara de material, modo de mesclagem, opacidade e desfoque do canal.
  A prévia respeita a ordem das peças e canais e não rasteriza a tela inteira.
- A Win32 limita a prévia interativa de materiais a 500 px e usa o timer
  de quadros existente. O desenho definitivo e a exportação mantêm
  a resolução nativa. Os pixels da prévia não entram no cache da pintura
  ou do quadro definitivo, nem tornam a peça editada ou o projeto sujo.
- **Editar última** recupera o tipo, cores, opacidade, PNG, máscara e
  direção da última operação de material do canal. As opções alteram o
  rascunho; arrastar um novo eixo altera posição, rotação e escala.
  **Aplicar** substitui a operação; **Cancelar** ou Esc descartam o rascunho.
- A base anterior à operação é preparada uma única vez: usa blocos
  compartilhados do delta de undo, ou reconstrói a história anterior
  se o delta foi removido do cache. O motor rejeita bases obsoletas.
  A troca dos pixels ocorre somente após validar e rasterizar a nova
  operação; o histórico anterior e a máscara original são preservados.
- O formato continua avatar-native-11, inclusive para materiais
  reeditados. Testes comparam a prévia e o resultado final pixel a pixel,
  testam cancelar, editar, desfazer/refazer e salvar/reabrir.
- Limites: apenas o material que é a última operação do canal pode ser
  reeditado. A aplicação substitui esse registro; desfazer remove a
  aplicação atualizada (não restaura separadamente suas configurações
  antigas). A base de edição é temporária e pode consumir memória extra;
  seu tamanho não aparece nas estatísticas dos caches.

## Etapa 27 — Biblioteca de materiais e precisão

- O novo painel **Materiais / precisão** permite selecionar oito materiais
  prontos (gradiente de sombra, luz radial, listras, xadrez, pontos, algodão,
  sarja e tricô), criar materiais personalizados e editar a última aplicação.
- A biblioteca de materiais personalizados é independente dos projetos.
  Salva nome, tipo, cores, opacidade, escala, ângulo e o PNG compartilhado
  incorporado; o arquivo original não é necessário após salvar o material.
  Limites: 64 materiais, PNG de até 512 × 512 px e 8 MiB de pixels
  de imagens distintas. A importação substitui os materiais personalizados
  após validar o arquivo; os oito materiais prontos permanecem disponíveis.
- Na Win32, a biblioteca local usa
  `%LOCALAPPDATA%/AvatarStudio/materials.avmaterial`. Também é possível
  importar e exportar arquivos `.avmaterial` para outros computadores.
- Os controles de escala (comprimento do eixo em pixels nativos) e ângulo
  (graus) podem ser usados no modo preciso: clicar posiciona a origem,
  arrastar move a origem sem alterar a escala e o ângulo. No modo livre,
  o arraste define o eixo. **Definir** atualiza os parâmetros e, durante
  a edição da última aplicação, atualiza o rascunho. O extremo do eixo
  pode ultrapassar a tela, até 16384 px de comprimento; a origem permanece
  dentro dela. Padrões repetidos têm período mínimo efetivo de 4 px.
- Três novos padrões procedurais de tecido, algodão, sarja e tricô, funcionam
  com o compositor, máscaras, seleção, prévia e histórico existentes.
  São texturas estilizadas, não uma simulação física de tecido.
- O formato `avatar-native-12` é gravado quando há novos padrões de tecido
  ou eixos de material que terminam fora da tela. Projetos que não usam
  esses recursos conservam o formato anterior aplicável. A leitura das
  versões anteriores permanece disponível.

## Etapa 28 — Auditoria de migração e entrega portátil

A prioridade é concluir a migração das ferramentas existentes em Lua 1.6;
não foi acrescentado um novo tipo de pincel, acabamento ou ferramenta.
A auditoria, escopo, testes e limitações estão em [AUDITORIA.md](AUDITORIA.md).

- Aba Cores com os 26 campos autorais, edição HEX, seletor e 18 tons de pele.
- Presets Plano, Suave, Cartoon e Dramático; restauração dos efeitos;
  reinício separado por catálogo; cor e ordenação das sobrancelhas;
  remoção de texturas automáticas; nomes específicos das texturas.
- Limpeza do canal e cor uniforme de sombra/luz, sem destruir os traços;
  formato nativo 13 somente quando a cor uniforme está definida.
- Exportação junta PNG transparente ou com fundo e projeto nativo
  `.avatar` (textual, aceita importação dos TXT legados), com sufixos para
  nomes já existentes, pasta persistente e restauração da última exportação.
- O CI cria um ZIP portátil com o executável na raiz; o teste
  `avatar_win32_ui_smoke` cria uma janela Win32 com artes sintéticas e
  aciona controles, eventos de mouse, undo/redo e exportação.
- O legado Lua e seus arquivos não são alterados. Veja
  [PORTABLE-WINDOWS.txt](PORTABLE-WINDOWS.txt) para instalação.

Validação pendente fora do CI: comparar visualmente ambos os editores com
as artes privadas, verificar drivers de mesa digitalizadora e executar no
Windows 10 real. Não iniciar novas funcionalidades nesta fase.

Limitações: o raster integral só é materializado mediante a API raster();
originais de peças editadas ficam residentes e o undo de operações fora
do cache ainda reproduz os traços restantes. Os caches não são um limite
da memória total do processo.
O projeto usa testes sintéticos; a equivalência dos shaders com as artes
privadas e o desempenho no Windows precisam de validação. O motor completo
de pincéis do Krita ainda não foi integrado; o build MSVC/Win32 da etapa 27 passou no CI; a etapa 28 requer nova compilação e validação visual com o acervo autoral.


### Correções 0.28.1

Sem novas ferramentas ou mudança de formato. O painel Win32 usa um
contêiner com rolagem vertical, mantém as abas visíveis e quebra a barra
superior em duas linhas em janelas estreitas. A troca de acervo valida os
PNGs selecionados antes de descartar o documento, e aceita selecionar a
pasta assets diretamente. A leitura de preferências rejeita caminhos
inválidos e excessivos. O teste Win32 inclui janela de 800 × 540,
catálogo vazio e fluxo com PNGs sintéticos de 2000 × 2000.

### Correções 0.28.2

- Validação das imagens antes de mudar peças, catálogo, aleatorizar, restaurar ou carregar projetos.
- Reabertura do acervo escolhido e preferências de caminho gravadas atomicamente.
- Importação TXT exige o catálogo original; projetos nativos de catálogo único continuam aceitos após instalar o segundo.
- Testes adicionais integrados ao CTest existente. Sem alterações no formato de projeto ou nas ferramentas de edição.

### Auditoria de paridade 0.28.3

- Recuperados ajustes que ativam automaticamente os efeitos do Lua, cores prontas específicas e cor sugerida da íris, HEX/paleta de cor uniforme dos canais sombra/luz, cursor de pincel e zoom mínimo de 50%, com enquadramento independente por modo.
- O teste `avatar_win32_ui_legacy_parity` percorre comandos Win32 com os dois catálogos sintéticos de 14 categorias, todos os campos de cor e os fluxos de edição/edição manual/exportação/restauração.
- Nenhuma ferramenta ou formato novo. As diferenças de interface e de renderização e a necessidade de aceitação do acervo privado no Windows 10 estão em AUDITORIA.md.
