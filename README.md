# Avatar Studio — 1.2

Editor local de avatares em Lua / LÖVE 11.5 para Windows e outras plataformas compatíveis.

## Instalação

1. Instale LÖVE 11.5.
2. Baixe o código deste repositório.
3. O proprietário deve fornecer separadamente o pacote privado de artes. Extraia-o na raiz do código, para que existam as pastas `assets/Retrato/`, `assets/corpo_inteiro/` e, opcionalmente, `generated/`.
4. No Windows, execute `iniciar.bat`. Em outros sistemas, execute `love .` na raiz.

Sem o pacote artístico, a interface abre, mas não há personagens para montar. Nenhum PNG, PSD, mapa de normais ou pacote artístico é distribuído neste repositório.

## Editor

- Alternador **Retrato / Corpo inteiro**, com seleções e cores independentes durante a sessão.
- Cabelos em camadas selecionados em pares; cabelos completos são uma alternativa. A ordem autoral de composição é base corporal primeiro, cabelo de fundo depois, e cabelo da frente nas camadas superiores, nos dois catálogos.
- Roupas completas são exclusivas em relação à combinação superior/inferior.
- Calçados e meias disponíveis no corpo inteiro, conforme o catálogo instalado.
- Cores: pele, cabelo, íris, acessórios, roupas, calçados e detalhes dos tecidos. Superior e inferior têm suas próprias três cores no modo corpo inteiro.
- Vermelho original da estampa e tons de cinza dos detalhes metálicos não são cores personalizáveis; a cor do tecido não os altera.
- A dobra cinza nos dois primeiros shorts do corpo inteiro segue automaticamente a cor inferior principal, mais clara.
- Aba **Olhos**: seções Formato, Íris e Ajustes, cinco formatos originais por catálogo com miniaturas reais do PNG, galeria de 38 estilos com miniaturas circulares renderizadas pelo próprio shader, cores e estilos independentes para cada olho, entrada HEX, pupila, reflexos, contorno e restauração exclusiva dos olhos. Selecionar uma íris em um formato fechado troca para um olho aberto, quando disponível.
- Oito estilos sobrenaturais e os 17 modelos procedurais adicionais recuperados das versões privadas 09/10 do próprio projeto, incluindo a categoria Ninja com referências a Naruto (interpretações procedurais, sem imagens oficiais). Os modelos ninja têm uma cor inicial sugerida que pode ser alterada livremente. O identificador antigo de coração continua funcionando em projetos salvos, mas não aparece na galeria. Arquivos de projeto 09/10 com IDs antigos são remapeados automaticamente.
- Acabamento organizado em Luz, Pele, Contornos e Opções. Quatro presets de iluminação, ajustes com valores visíveis, comparação com/sem efeitos que conserva as escolhas e restauração exclusiva. A iluminação procedural responde à direção em peças sem mapas de normais (inclusive corpo inteiro); brilho, sombra cartoon, temperatura, rubor e sardas são independentes. Alterar um efeito sai automaticamente da visualização dos PNGs originais. A cor do contorno pode ser escolhida diretamente em Efeitos > Contornos; editar HEX ou escolher uma cor ativa o contorno personalizado automaticamente. A sombra cartoon segue as normais locais do contorno e das costuras; braços, pernas, calçados e face têm curvaturas locais. Direção e altura da luz são ajustáveis; as sombras têm contraste limitado e não acumulam duas faixas de escurecimento.
- Exportação PNG transparente em 2000 × 2000 e TXT com modo e seleção; restaurar mantém compatibilidade com o TXT antigo (retrato).

O catálogo é lido do disco. Use PNGs alinhados à base com fundo transparente; nomes numéricos estáveis, com o mesmo número em cabelo frente/atrás. O motor não envia informações a servidor ou API.

## Código e artes

O código está disponível para consulta, estudo e cópia, conforme a proposta do autor. O projeto não autoriza a comercialização do gerador nem sua conversão em API sem autorização do autor. As artes são independentes: a publicação do código não concede autorização para copiar ou redistribuir o acervo artístico.

## Testes

`lua tests/smoke.lua` (ou `texlua tests/smoke.lua`). O teste usa um ambiente LÖVE simulado, sem imagens privadas, para verificar os modos, camadas, seleção, estados e exportação. Também execute `python tests/shader_check.py` em Linux com Mesa EGL/GLES para verificar o shader, as cores fixas, os 39 identificadores compatíveis, transparência da miniatura, heterocromia e resposta a luz, volume, sombra, brilho, temperatura e rubor. Para conferir a interface completa, execute o programa em LÖVE 11.5 com o pacote instalado.

Teste visual opcional com o pacote privado: `python tests/artwork_visual_check.py --assets-root . --output artwork_qa.png` (Linux, Mesa EGL/GLES, Pillow e NumPy). Gera uma comparação de ambos os catálogos, sem alterar as artes. A imagem resultante é privada.

**Texturas (Efeitos > Texturas):** roupa (trama, jeans, malha), pele (grão fino, poros suaves, papel) e cabelo (fios finos, ondulado, granulado), com intensidade por material, escala global, modo liso e remoção. As texturas são procedurais e restringidas às áreas tingíveis. O motor reconstrói misturas de marcadores nas bordas; no tênis 003 os marcadores magenta FF00FF e FF2BFE, usados nos painéis correspondentes de cada pé, seguem ambos a cor Detalhe / tênis 3. Nenhuma arte é editada. Iluminação é uma aproximação 2D, não simulação de oclusão 3D entre camadas.
