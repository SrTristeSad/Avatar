# Avatar Studio — 1.6

> **Avatar Studio Native 0.28.3 — Windows x64:** editor C++20 com interface Win32. [Baixe o ZIP portátil do build Windows](https://github.com/SrTristeSad/Avatar/actions/workflows/native-windows.yml) (artefato Avatar-Studio-Native-Windows-x64), extraia e execute AvatarStudio.exe. Escolha a pasta do acervo privado em Artes; ela será memorizada para as próximas aberturas. Não é necessário instalar Lua/LÖVE ou compilar. Consulte [a auditoria da migração](engine/AUDITORIA.md) e [as instruções](engine/PORTABLE-WINDOWS.txt). A versão Lua 1.6 está preservada abaixo para compatibilidade.

Editor local de avatares em Lua / LÖVE 11.5 para Windows e outras plataformas compatíveis.

## Instalação

1. Instale LÖVE 11.5.
2. Baixe o código deste repositório.
3. O proprietário deve fornecer separadamente o pacote privado de artes. Extraia-o na raiz do código, para que existam as pastas `assets/Retrato/`, `assets/corpo_inteiro/` e, opcionalmente, `generated/`.
4. No Windows, execute `iniciar.bat`. Em outros sistemas, execute `love .` na raiz.

Sem o pacote artístico, a interface abre, mas não há personagens para montar. Nenhum PNG, PSD, mapa de normais ou pacote artístico é distribuído neste repositório.

## Editor

- Alternador **Retrato / Corpo inteiro**, com seleções e cores independentes durante a sessão.
- Cabelo da frente e de trás têm seletores independentes; cabelo completo continua uma alternativa exclusiva, e escolher frente/trás desativa o completo. A ordem autoral de composição é base corporal primeiro, cabelo de fundo depois, e cabelo da frente nas camadas superiores, nos dois catálogos.
- Roupas completas são exclusivas em relação à combinação superior/inferior.
- Calçados e meias disponíveis no corpo inteiro, conforme o catálogo instalado.
- Cores: pele, cabelo, íris, acessórios, roupas, calçados e detalhes dos tecidos. Superior e inferior têm suas próprias três cores no modo corpo inteiro.
- Vermelho original da estampa e tons de cinza dos detalhes metálicos não são cores personalizáveis; a cor do tecido não os altera.
- A dobra cinza nos dois primeiros shorts do corpo inteiro segue automaticamente a cor inferior principal, mais clara.
- Aba **Olhos**: seções Formato, Íris e Ajustes, cinco formatos originais por catálogo com miniaturas reais do PNG, galeria de 38 estilos com miniaturas circulares renderizadas pelo próprio shader, cores e estilos independentes para cada olho, entrada HEX, pupila, reflexos, contorno e restauração exclusiva dos olhos. Selecionar uma íris em um formato fechado troca para um olho aberto, quando disponível.
- Oito estilos sobrenaturais e os 17 modelos procedurais adicionais recuperados das versões privadas 09/10 do próprio projeto, incluindo a categoria Ninja com referências a Naruto (interpretações procedurais, sem imagens oficiais). Os modelos ninja têm uma cor inicial sugerida que pode ser alterada livremente. O identificador antigo de coração continua funcionando em projetos salvos, mas não aparece na galeria. Arquivos de projeto 09/10 com IDs antigos são remapeados automaticamente.
- Acabamento em Luz, Pele, Contornos, Texturas e Opções. A iluminação é exclusivamente 2D: faixas planas de cor derivadas da silhueta e das costuras, luz de recorte, sombras projetadas por deslocamento das máscaras de cabelo frontal e roupas sobre camadas inferiores. Não usa mapa de normais, gradiente de esfera nem reflexão 3D. Direção, largura, distância, cor e intensidade das sombras são ajustáveis. Comparação com/sem efeitos preserva as escolhas. A cor do contorno é editável diretamente em Efeitos > Contornos. As sombras são uma aproximação artística, não uma reconstrução de profundidade real. A faixa automática da silhueta foi desativada no rosto/queixo; a sombra projetada do cabelo ainda pode ser ajustada.
- Exportação PNG transparente em 2000 × 2000 e TXT com modo, seleção e acabamento. Use **Definir pasta** na barra inferior para escolher uma pasta existente (seletor do Windows ou caminho digitado/colado). A pasta inicial é a do projeto extraído, não AppData. **Abrir pasta** abre o destino selecionado; **Restaurar** abre o último TXT exportado, ou o antigo projeto interno quando disponível. O LÖVE grava somente as preferências de caminho na pasta interna; os novos PNG/TXT são escritos no destino externo. Nomes repetidos recebem um sufixo.

O catálogo é lido do disco. Use PNGs alinhados à base com fundo transparente; nomes numéricos estáveis, com o mesmo número em cabelo frente/atrás. O motor não envia informações a servidor ou API.

## Código e artes

O código está disponível para consulta, estudo e cópia, conforme a proposta do autor. O projeto não autoriza a comercialização do gerador nem sua conversão em API sem autorização do autor. As artes são independentes: a publicação do código não concede autorização para copiar ou redistribuir o acervo artístico.

## Testes

`lua tests/smoke.lua` (ou `texlua tests/smoke.lua`). O teste usa um ambiente LÖVE simulado, sem imagens privadas, para verificar os modos, camadas, seleção, estados e exportação. Também execute `python tests/shader_check.py` em Linux com Mesa EGL/GLES para verificar o shader, as cores fixas, os 39 identificadores compatíveis, transparência da miniatura, heterocromia e resposta às faixas 2D, sombra projetada, largura, luz de recorte, temperatura, texturas e rubor. Para conferir a interface completa, execute o programa em LÖVE 11.5 com o pacote instalado.

Teste visual opcional com o pacote privado: `python tests/artwork_visual_check.py --assets-root . --output artwork_qa.png` (Linux, Mesa EGL/GLES, Pillow e NumPy). Gera uma comparação de ambos os catálogos, sem alterar as artes. A imagem resultante é privada.

**Texturas (Efeitos > Texturas):** 14 categorias agrupadas em Roupas, Cabelos, Rosto e Outros. Cabelo frontal, traseiro e completo têm acabamento/contorno independentes. Olhos, sobrancelhas, nariz e boca têm controles de contorno por camada e atalhos para os ajustes existentes, sem aplicar texturas sobre expressões. Meias e acessórios ficam disponíveis quando houver artes instaladas. Roupas e calçados têm trama, jeans, malha, cetim, linho e listras. Cabelo tem fios desenhados, mechas curvas e brilho anime, restringidos à região do cabelo. Pele tem grão fino, poros suaves e papel. Intensidade, escala, multiplicadores de sombra e luz são conservados separadamente por número de peça e por catálogo, inclusive os três tipos de cabelo, corpo, roupas e calçados. Nenhuma textura altera o PNG original. Selecione uma roupa na aba Peças antes de editar seu acabamento. O motor conserva a correção do laço e do tênis 003, com os dois magentas seguindo a cor Detalhe / tênis 3. Os antigos mapas de normais permanecem no pacote artístico por compatibilidade, porém não são utilizados pela iluminação 2D.

Teste de exportação externa: crie uma pasta vazia e execute texlua tests/export_check.lua "/caminho/pasta de teste"; verifica escrita binária PNG/TXT, caminhos com espaços, nomes repetidos e falhas de destino. O diálogo Windows e a execução completa do LÖVE precisam ser conferidos no Windows.

## Pintura manual (Efeitos > Pintar)

1. Escolha uma peça ativa (corpo, cabelo frontal/traseiro/completo, roupa, calçado, meia ou acessório).
2. Selecione **Sombra manual** ou **Luz manual**, escolha **Pincel** e arraste sobre a prévia. O botão direito desloca o avatar; a roda altera o zoom.
3. Ajuste tamanho, borda suave e fluxo do pincel antes de pintar. Use **Opacidade** e **Dissolver borda** para modificar toda a pintura do canal, inclusive traços anteriores.
4. Selecione Normal, Multiplicar, Sobrepor, Luz suave, Tela ou Adicionar. Cada canal tem uma cor modificável por HEX ou paleta. Multiplicar é o padrão da sombra; Tela, o padrão da luz.
5. Use Borracha, Desfazer/Refazer (Ctrl+Z/Ctrl+Y) ou Limpar (duas confirmações). Role o painel para acessar todos os ajustes.

As pinturas são máscaras 2D por peça, canal e catálogo, recortadas às áreas de material editável da arte; contornos, transparência e detalhes protegidos permanecem intactos. As máscaras não alteram os PNGs. O TXT de exportação guarda os traços e a mesclagem; Restaurar os recupera. A máscara interna tem 1024 × 1024 e é interpolada na exportação de 2000 × 2000. A pintura manual é independente da luz automática; para usar só a pintura, escolha Luz > Plano. Sem efeitos oculta as pinturas sem apagá-las. Limite por catálogo: 600 traços e 12000 pontos.

**Sorteio de pele:** o botão Aleatório sorteia também a pele, em 18 tons agrupados em seis faixas do muito claro ao muito escuro. Cada faixa aparece uma vez em cada ciclo de seis sorteios consecutivos por catálogo, com ordem embaralhada e sem repetição consecutiva de faixa. Roupas, cabelos e olhos não dependem da pele. Em Cores > Pele, os 18 tons também podem ser escolhidos manualmente; o seletor livre e HEX continuam disponíveis.

## Paletas coordenadas e interface 1.6

Aleatório usa uma das 16 famílias de cores em outfit_palette.lua. A roupa inteira, superior e inferior, calçados, enfeites e acessórios compartilham papéis de cor (principal, companheira, contraste, neutra). O cabelo usa tons naturais compatíveis com a temperatura da paleta ou uma opção fantasia da própria família. A pele continua sendo sorteada independentemente em seis faixas, sem condicionar roupa, cabelo ou íris. Em Cores, use Sortear cores para mudar apenas a paleta, conservando a pele, peças, fundo, rubor, contorno e efeitos. Os presets são editáveis; HEX e seletor livre continuam disponíveis.

A aba Cores foi dividida em Rosto, Cabelo, Roupa, Pés e Geral (conforme o catálogo). O editor usa controles de desktop compactos com realce discreto, separadores, barra de exportação e indicador de rolagem. Teste a interface completa no LÖVE 11.5 antes de distribuir.

Testes de paleta: texlua tests/outfit_palette_check.lua e texlua tests/skin_palette_check.lua.
