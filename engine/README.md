# Avatar Paint — núcleo C++ (etapa 1)

Biblioteca raster C++20, sem Lua, Qt, GPU ou WebView nesta etapa. O editor Lua 1.6
permanece utilizável enquanto a nova implementação é migrada. Nenhuma arte
privada é incluída. A nova biblioteca ainda não é chamada pelo editor.

## Compilar e testar

Windows (Visual Studio 2022, ferramentas C++ e CMake):

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Linux:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Teste direto sem CMake:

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
- A composição final sobre tela RGBA8 é oferecida por compositeOver; a ordem
  das peças do catálogo deve ser definida pelo motor de avatares.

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

## Próximas migrações

1. Catálogo PNG, máscaras de materiais e composição conforme a ordem Lua 1.6.
2. Renderização GLSL e conversão dos 38 estilos de íris, acabamentos existentes,
   recoloração, iluminação 2D e texturas completas.
3. Pincéis adicionais, pintura interativa incremental e integração seletiva
   com o Krita 4.4.8, quando houver benefício medido.
4. Persistência, importação TXT 1.6 e exportação PNG transparente.
5. Interface C++ e validação do fluxo com o acervo real no Windows.

Limitações: renderização CPU, raster integral por camada utilizada, replay
integral no undo, sem integração de caneta/GUI, sem serialização nem carregador
PNG nesta etapa. A pressão é recebida pela API, ainda não do driver. Os testes
usam pixels sintéticos; desempenho com artes reais e compilação Windows
precisam ser verificados.
