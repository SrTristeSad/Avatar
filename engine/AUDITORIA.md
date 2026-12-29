# Auditoria Avatar Studio: Lua 1.6 → C++ 0.28

**Objetivo:** entregar o aplicativo nativo funcional, recuperar as funções
existentes e interromper a expansão de escopo. Base analisada:
`f2403277812f0878e8d6ef4374c245f7a31487d9` (0.27), incluindo README,
main.lua, conf.lua, testes Lua, cabeçalhos, motor, projeto e interface Win32.
A versão 0.27 passou no CI Windows (52460396033).

| Área do Lua 1.6 | Motor C++ / Win32 | Resultado desta revisão |
|---|---|---|
| Dois catálogos independentes, 14 categorias, PNGs, exclusão cabelo e roupa | Catalog, CharacterEngine, Peças | Preservado |
| Ordem das camadas, sobrancelhas atrás/frente, vínculo de cor | CharacterEngine, Palette | Controles recuperados em Cores |
| 26 cores, HEX, seletor livre, 18 peles, paletas coordenadas | Palette, EditorSession | Todos os campos acessíveis em Cores; presets mantidos |
| Aleatório de avatar e paleta sem trocar seleção/pele | CharacterEngine::randomize e randomColors | Preservado |
| Íris, cinco formatos, 38 estilos e ID antigo, heterocromia, pupila, brilho, reset | iris.cpp, EditorSession, Olhos | Preservado; recuperadas cores sugeridas e reset do contorno |
| Iluminação 2D, quatro presets, sombra projetada, recorte, cor, ângulo e elevação | effects.cpp, Efeitos | Presets conectados; edição reativa |
| Rubor, sardas, contornos, acabamento individual | effects.cpp, Finish, Efeitos | Preservado; nomes de materiais e comportamento de ativação corrigidos |
| Texturas do cabelo, pele, roupa, calçado e remoção global | effects.cpp, Finish | Nomes por categoria e remoção restaurados |
| Sombra/luz manual, borracha, fluxo, suavidade, opacidade, blur, seis blends | Paint/Layer, Pintura | Preservado; cor uniforme do canal e limpeza restauradas |
| Navegação, zoom, pan, fundo e comparação de efeitos | CanvasViewport, Win32 | Botão direito restaurado; demais controles preservados |
| Reiniciar avatar, restaurar só efeitos, preservar outro catálogo | CharacterEngine, EditorSession | Recuperado com confirmação de ações destrutivas |
| Exportar PNG + projeto, pasta externa, nomes sem colisão, restaurar última | exportPair, Save/Export, menu Arquivo | Recuperado; projeto textual .avatar registra os dois catálogos |
| Importar TXT e traços antigos | loadProject | Preservado; cor uniforme dos canais antigos recuperada |

Ferramentas já presentes nas etapas anteriores (seleções, balde, formas, PNG,
transformação, pincéis, materiais, guias, simetria) continuam conectadas
aos painéis existentes; nenhuma foi removida ou ampliada nesta revisão.

## Testes e entrega

- `avatar_migration_test`: 26 campos, HEX inválido, 18 peles, presets,
  textura, cor global de canal sem alterar o raster, compatibilidade de
  renderização, exportação não sobrescritora, reabertura, limpeza e
  restauração independente dos catálogos.
- `avatar_win32_ui_smoke`: janela e controles reais com arte sintética,
  navegação pelos 11 painéis de pintura, comandos de cores/efeitos,
  mouse, undo/redo, troca de modo e exportação/reabertura.
- Os demais testes de regressão do C++ permanecem no CTest.
- O build Windows usa libpng e runtime estáticos x64. O ZIP resultante
  tem AvatarStudio.exe diretamente na raiz e instruções de uso.

## Limitações e diferenças conhecidas

- O editor Win32 usa controles do Windows e um fluxo compacto, não é uma
  cópia visual pixel a pixel do LÖVE. Galerias usam paginação e seletor
  nativo de cores; os campos HEX estão na aba Cores e no painel pincéis.
- Os efeitos e íris são um porte CPU do shader original. As artes privadas
  não estão neste repositório; não foi possível atestar paridade visual
  pixel a pixel nem medir desempenho no acervo real.
- A importação TXT recalcula os antigos traços de máscaras (1024 px) na
  resolução nativa; pequenas diferenças de aparência são possíveis.
  O motor C++ grava .avatar textual (v13 somente com cor uniforme em canal).
  O Lua não lê o novo formato; seus projetos originais não são alterados.
- A cor uniforme é optativa para não destruir desenhos multicoloridos
  criados no editor C++. A limpeza de canal remove o histórico, como no Lua.
  Restaurar efeitos limpa todas as pinturas do catálogo atual (solicita
  confirmação), mas não troca peças nem os outros campos da paleta.
- O motor completo do Krita não está incorporado: o raster C++ usa suas
  próprias rotinas e pequenas referências/componentes de mesclagem.
- O executável destina-se a Windows 10/11 x64; o runner GitHub é Windows,
  não uma máquina Windows 10 física. Testes de aparência, interação humana
  e pressão de uma mesa com Windows Ink ainda requerem aceitação local.
- As artes não são empacotadas e são indispensáveis para montar avatares.


## Correções de uso 0.28.1

- Painel lateral com rolagem nativa; barra superior em duas linhas para
  janelas estreitas. Nenhuma ferramenta foi adicionada.
- A abertura sem artes mantém o editor acessível, mas bloqueia exportação
  e pintura sem peça. A troca de acervo pré-valida a composição inicial
  e preserva a sessão atual ao detectar pasta inválida.
- Preferências de caminho têm leitura limitada e validação UTF-8.
- Testes adicionais no CI: janela reduzida e rolagem até Desfazer, controle
  de tamanho do pincel por notificação Win32, abertura sem acervo,
  troca de pasta, resolução de prévia e exportação reais de 2000 × 2000.
  As artes são sintéticas; não substituem a auditoria visual no Windows 10.

## Auditoria de estabilidade 0.28.2

- A seleção de PNG valida o arquivo e as dimensões antes de substituir a peça.
  Mudar de catálogo, aleatorizar e reiniciar também validam antes de concluir;
  uma falha preserva a composição anterior e os controles voltam à seleção real.
- Carregar um projeto verifica os PNGs selecionados dos dois catálogos antes
  de trocar de documento, inclusive peças sem pinturas. Importar TXT sem o
  catálogo original não converte silenciosamente as seleções em peças vazias.
  Projetos nativos salvos com somente um catálogo podem ser abertos depois
  da instalação do segundo (o primeiro corpo do novo catálogo é selecionado).
- A pasta de artes escolhida é mantida nas preferências locais e reaberta
  automaticamente. Se o caminho salvo desaparecer ou deixar de ser válido,
  o editor volta à localização normal; um caminho explícito na linha de comando
  tem precedência. A gravação de preferências usa arquivo temporário e substituição.
- Exceções durante a conclusão de traços ao fechar não são encaminhadas ao
  fechamento padrão do Windows. O usuário pode recuperar a sessão.
- Regressões: PNG corrompido e dimensões incorretas, seleção/mudança de modo
  inválida sem alteração do avatar, importação sem acervo, catálogo adicionado
  posteriormente, preferência UTF-8 com acentos, reinício e fallback.
- Sem ferramentas novas, sem mudança do formato de projeto. A validação com
  o acervo privado e uma instalação física de Windows 10 continua necessária.

## Última auditoria de paridade funcional 0.28.3

Referência congelada: `main.lua` (blob `e0834ab9ede254bd2911132cc4bd72557a26a9e3`),
`paint.lua`, `export.lua`, `outfit_palette.lua`, `skin_palette.lua`,
README Lua 1.6, testes Lua e código nativo no commit `f1cdca48f8c25cd32416fbc5c1df1a7bda5f8173`.
A revisão comparou as ações de `love.draw`, `drawEyes`, `drawEffects`,
`drawPaint` e eventos do mouse/teclado com WM_COMMAND, WM_HSCROLL,
CanvasProc, EditorSession, CharacterEngine e persistência.

| Função original | Controle nativo | Validação |
|---|---|---|
| Catálogos, 14 categorias, seleção/nenhuma peça, exclusividade | Modo/Peças, categorias e galeria | UI + character_test |
| 26 campos, 18 peles, presets de íris/sombra/linha, HEX e cor livre | Cores, seletores nativos, Cores prontas | UI + migration_test + revisão do diálogo |
| Sorteio coordenado, pele independente, vínculo e ordem de sobrancelhas | Peças/Cores | UI + project_test |
| Formatos, IDs 0–38, heterocromia, cor sugerida, pupila e brilho, reset | Olhos; HEX em Cores | UI + editor_test + effects_test |
| Luz, quatro presets, sombra entre peças, direção, distância, largura, recorte, temperatura | Efeitos > Luz e sombra | UI + effects_test |
| Rubor, dispersão, sardas, opacidade, tamanho e semente | Efeitos > Pele | UI + effects_test |
| Contorno, tolerância, olhos/boca, acabamento por peça, texturas e remoção | Efeitos > Contornos / Textura e acabamento | UI + effects_test |
| Original / com e sem efeitos, fundo | Peças / barra superior | UI + character_test |
| Sombra/luz, pincel/borracha, tamanho, fluxo, suavidade, opacidade, desfoque, seis mesclas, HEX e cores prontas do canal, undo/redo/limpar | Pintura > Pincéis/Camada | UI + migration_test + paint/history tests |
| Zoom até 50%, pan, enquadramento independente, cursor de pincel | Canvas / Enquadrar | UI + editor_test |
| Reset avatar/efeitos/olhos, preservando catálogo não ativo | Avatar/Olhos | UI + migration_test |
| Exportar PNG/projeto sem colisão, restaurar, abrir pasta e escolher destino | Arquivo / Exportar | UI para exportar e restaurar; project/migration tests; diálogos do SO revisados |
| TXT original antigos, formatos e traços; projetos C++ | Abrir / Restaurar | project_test + migration_test |

Correções desta etapa: os sliders que no Lua ativam o efeito correspondente
(direção/distância/largura da luz, rubor, sardas e contorno) fazem o mesmo
no Win32; ajustar pupila/brilho sai da visualização de arte bruta; o contorno
por peça habilita o contorno global e as opções de face quando aplicável.
Restauradas as cores originais específicas no seletor de presets, a ação
Usar cor sugerida para íris, o HEX e as seis cores prontas de tintura de
canal. A roda permite zoom de 50% a 800%; cada modo guarda zoom e pan; o
cursor circular acompanha o pincel. Recuperado o fallback do último TXT
interno quando o caminho de exportação anterior deixou de existir.

O teste adicional `avatar_win32_ui_legacy_parity` monta as 14 categorias
por modo, aciona as mensagens dos controles Win32 e verifica estados do
motor e arquivos exportados. A interface não replica todos os atalhos
e agrupamentos visuais antigos: por exemplo Ctrl+S salva o projeto e
Exportar gera o par PNG/.avatar; a antiga escolha de caminho digitado é
substituída pelo seletor do Windows. O novo formato conserva os dois
catálogos; o pincel nativo pode usar cores por traço, e a tinta uniforme
de máscara antiga é optativa. O comportamento gráfico exato do shader
e pressão física não foram verificados com o acervo privado. A auditoria
é de ações funcionais, não uma garantia de paridade visual pixel a pixel.
