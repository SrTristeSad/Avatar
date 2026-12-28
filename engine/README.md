# Avatar Studio Native — núcleo C++ (etapa 2, 0.2.0)

Bibliotecas raster e de composição C++20, sem Lua, Qt, GPU ou WebView nesta etapa.
A leitura e gravação PNG usa libpng (1.6 com API simplificada). O editor Lua 1.6
permanece utilizável enquanto a nova implementação é migrada. Nenhuma arte
privada é incluída. A nova biblioteca ainda não é chamada pelo editor.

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

## Próximas migrações

1. Conversão dos 38 estilos de íris, acabamentos existentes, iluminação 2D
   automática (incluindo sombras projetadas), sardas e texturas completas.
2. Portar as paletas de sorteio, ajustes individuais e a pintura interativa
   incremental, com integração seletiva de pincéis adicionais do Krita.
3. Persistência, importação TXT 1.6 e salvamento de traços e ajustes.
4. Interface C++ e validação do fluxo com o acervo real no Windows.

Limitações: renderização CPU, raster integral por camada usada, replay
integral no undo. A recoloração de olhos é plana nesta etapa. A pintura e
textura novas estão integradas à composição CPU, mas os efeitos automáticos
do GLSL de 1.6 ainda não foram migrados. Sem GUI, driver de caneta, persistência
ou importação TXT até agora. Os testes de catálogo usam PNGs sintéticos, não o
acervo privado. A compilação CMake/MSVC e o desempenho no Windows ainda
precisam ser verificados. A proteção de materiais precisa de validação visual
com as artes originais.
