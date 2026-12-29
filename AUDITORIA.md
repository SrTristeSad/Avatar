# Auditoria consolidada — Avatar Studio 1.4

Documento histórico da versão Lua/LÖVE. O código e os testes dessa versão
foram removidos; consulte `engine/AUDITORIA.md` para a migração ao editor
nativo atualmente mantido.

| Área | Problema encontrado | Correção |
|---|---|---|
| Peças | A frente era ocultada do painel e forçada a seguir o fundo ao escolher, sortear ou restaurar. | Seletores independentes, com cabelo completo exclusivo. Restaurar mantém IDs explícitos. |
| Composição | Risco de perder a ordem autoral ao separar os cabelos. | Corpo primeiro, cabelo de trás depois e cabelo da frente no topo; roupas e expressões preservadas. |
| Efeitos | Apenas seis grupos; ignorava camadas do rosto, cabelo traseiro/completo, acessórios e meias. | Todas as 14 categorias em quatro grupos; controles adequados a cada camada. Rosto mantém os desenhos, com contorno e atalhos, sem falsos controles de textura. |
| Acabamento | O cabelo compartilhava a mesma configuração. | Intensidade, escala, textura, sombra, luz e contorno por peça selecionada. |
| Rosto | Faixa de sombra artificial seguia a mandíbula. | Removida a faixa automática e luz de recorte nessa região; sombra projetada do cabelo preservada. |
| Exportação | PNG e TXT eram gravados na pasta interna do LÖVE. | Pasta externa escolhida; padrão é o diretório extraído do projeto, nomes únicos, erros visíveis e botão para abrir o destino. |
| Interface | Espaço excedente de rolagem e controle de sobrancelha repetido em cores não relacionadas. | Rolagem ajustada e vínculo exibido apenas para cabelo/sobrancelha. |
| Dados | Restauração parcialmente herdava estados anteriores. | Reinicializa o estado antes de aplicar o TXT e aceita os estilos antigos; não vincula IDs explicitamente salvos. |

## Verificação

- Sintaxe Lua; testes simulados do editor; shader compilado/executado no Mesa GLES; renderização usando PNGs reais dos dois catálogos.
- Teste de exportação em pasta externa existente com espaço/acento, leitura de bytes, dois salvamentos no mesmo segundo e falha de destino.
- As 82 artes e 35 mapas antigos de normais são mantidos no ZIP privado, byte por byte. O GitHub contém apenas código e documentação.
- Acessórios e meias não têm PNG no catálogo recebido. A interface os identifica e aceita arquivos instalados futuramente; não foram inventadas artes.
- Limitações: o seletor nativo PowerShell e a interface completa LÖVE 11.5 não foram executados no Windows neste ambiente; o campo de caminho digitável é a alternativa. A iluminação continua artística 2D aproximada, não sombra anatômica desenhada manualmente para cada peça.
