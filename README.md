# Avatar Studio — 0.9.1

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
- Aba **Olhos**: seleção de formato, galeria de 21 estilos com miniaturas renderizadas pelo próprio shader, cores independentes, entrada HEX, pupila, reflexos, contorno e restauração exclusiva dos olhos. Selecionar uma íris em um formato fechado troca para um olho aberto, quando disponível.
- Oito estilos sobrenaturais originais inspirados na estética geral de animes: Eclipse, Vórtice, Selo astral, Oráculo, Fenda, Prisma, Runas e Aurora. Não reproduzem símbolos específicos de franquias. O identificador antigo do estilo de coração continua funcionando em projetos salvos, mas não aparece na galeria.
- Efeitos, iluminação, contornos, sardas, rubor, zoom, panorâmica e fundo opcional.
- Exportação PNG transparente em 2000 × 2000 e TXT com modo e seleção; restaurar mantém compatibilidade com o TXT antigo (retrato).

O catálogo é lido do disco. Use PNGs alinhados à base com fundo transparente; nomes numéricos estáveis, com o mesmo número em cabelo frente/atrás. O motor não envia informações a servidor ou API.

## Código e artes

O código está disponível para consulta, estudo e cópia, conforme a proposta do autor. O projeto não autoriza a comercialização do gerador nem sua conversão em API sem autorização do autor. As artes são independentes: a publicação do código não concede autorização para copiar ou redistribuir o acervo artístico.

## Testes

`lua tests/smoke.lua` (ou `texlua tests/smoke.lua`). O teste usa um ambiente LÖVE simulado, sem imagens privadas, para verificar os modos, camadas, seleção, estados e exportação. Também execute `python tests/shader_check.py` em Linux com Mesa EGL/GLES para verificar o shader, as cores fixas, os 22 identificadores compatíveis, transparência da miniatura e heterocromia. Para conferir a interface completa, execute o programa em LÖVE 11.5 com o pacote instalado.
