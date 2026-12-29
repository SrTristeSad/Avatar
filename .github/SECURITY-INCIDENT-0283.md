# Acompanhamento da auditoria de segurança do Avatar Studio 0.28.3

**Estado: incidente aberto, binários não liberados.** O alerta grave relatado
no Windows 10 pelo usuário (`Trojan:Win32/Sabsik.FL.A!ml`) requer investigação;
uma verificação sem alertas em outra máquina não equivale a uma classificação
oficial de falso positivo. Não executar ou restaurar arquivos bloqueados.

## Resultados verificáveis em 29/12/2026

- [Compilação original](https://github.com/SrTristeSad/Avatar/actions/runs/52475758932).
  SHA-256 do EXE: `d12bd2a821de1e505140a91eed3e3d5be93034ab54e799a479972d4cda9adaf9`.
- [Auditoria inicial Windows](https://github.com/SrTristeSad/Avatar/actions/runs/52541381039):
  hash confirmado; o Defender não concluiu a análise porque a atualização de
  inteligência retornou falha RPC.
- [Compilação das correções](https://github.com/SrTristeSad/Avatar/actions/runs/52541381082):
  26/26 testes funcionais passaram. A etapa antivírus falhou ao atualizar
  inteligência; nenhum novo pacote foi publicado.
- [Auditoria independente](https://github.com/SrTristeSad/Avatar/actions/runs/52543684550):
  o Defender no Windows Server 2022 (job 162567736622) confirmou o hash do
  original, identificou ausência de assinatura Authenticode e completou a
  inspeção com mecanismo `1.1.26110.12`, inteligência `1.469.20.0`, atualizada
  em 29/12/2026. O log registrou nenhuma ameaça encontrada. O ClamAV
  (job 162567737220) foi instalado, mas não concluiu a atualização da base
  por erro ao ler a configuração temporária; não houve inspeção ClamAV.
- [Repetição controlada da auditoria](https://github.com/SrTristeSad/Avatar/actions/runs/52544035475):
  o Defender (job 162568951037) novamente confirmou o hash e registrou nenhuma
  ameaça com a mesma versão de inteligência atualizada. O ClamAV (job
  162568950552) falhou ao inicializar sua base local, antes de analisar o
  artefato. Nenhum resultado ClamAV foi obtido em qualquer tentativa.
- O libpng 1.6.59 usado no build inclui a correção publicada em
  https://github.com/pnggroup/libpng/security/advisories/GHSA-qvg3-h654-xq3j .
  O zlib 1.4 usado no build inclui correções de segurança anunciadas em
  https://github.com/madler/zlib/releases/tag/v1.4 .
  A consulta não demonstra inexistência de outras vulnerabilidades.

O workflow de auditoria inspeciona somente o artefato histórico exato, sem
executar nem distribuir o programa. O fluxo de distribuição permanece
bloqueado caso a validação antivírus obrigatória falhe. O código de
produção e as funcionalidades não foram modificados nesta etapa.

## Correção da validação do ambiente

Na [compilação de segurança 52547863796](https://github.com/SrTristeSad/Avatar/actions/runs/52547863796),
os 26 testes passaram, mas o novo controle de escopo detectou que a pasta de
empacotamento do runner GitHub estava excluída da análise do Defender. A
publicação foi bloqueada. Os resultados negativos anteriores do arquivo
original não podem ser tratados como verificações conclusivas enquanto o
escopo da análise não for confirmado. A causa da detecção no Windows 10 do
usuário continua desconhecida.

A auditoria agora verifica os mesmos arquivos em uma pasta dedicada e exige
que o próprio Defender confirme que cada arquivo está dentro do escopo de
inspeção. Não cria ou altera exclusões, não desativa proteções e não altera
o código de produção. A publicação do candidato depende de ambas as
inspeções, do original e do pacote recém-compilado.

## Próximo passo

Submeter, com consentimento do mantenedor, uma cópia exata do EXE original
ao [Microsoft Security Intelligence](https://www.microsoft.com/en-us/wdsi/filesubmission)
para investigação oficial da classificação. Não recuperar a cópia bloqueada
no computador para fazer isso. A investigação continua pendente.

## Resultado da verificação em pasta dedicada

A [execução 52548592922](https://github.com/SrTristeSad/Avatar/actions/runs/52548592922)
(job 162584664662) confirmou novamente o SHA-256 do EXE original e a ausência
de assinatura Authenticode. Apesar de usar pasta dedicada no volume C:, o
`MpCmdRun -CheckExclusion` retornou código 0 e informou explicitamente que
a pasta `C:\AvatarSecurityAudit-52548592922-1-original` está excluída.
O controle bloqueou a análise antes de autorizar a compilação seguinte.
Nenhum resultado válido de detecção foi obtido nessa execução e nenhum
pacote foi liberado. Não houve alteração das configurações de proteção.
É necessário um ambiente Windows com inspeção comprovadamente ativa e
aplicável aos arquivos, além da investigação oficial da classificação.
Os testes de integração em Windows Server 2022 não substituem um teste
interativo do aplicativo em Windows 10.

## Inspeção estática local do arquivo histórico

Sem executar o EXE, foi confirmada a identidade SHA-256 do original acima.
O ZIP histórico possui SHA-256
`16a1c53cf08f0086cf97d7338f4468503b869b1ca4048eaa4d3232acf35919ff`;
a verificação de integridade ZIP passou e o EXE contido é idêntico ao
EXE avulso. A estrutura do binário é PE32+ x64, subsistema GUI, sem
assinatura Authenticode e sem bytes adicionais após a última seção.
A revisão estática limitada das importações e seções não comprova ausência
de comportamento malicioso. Não houve execução do arquivo.

O fluxo independente ClamAV foi ajustado para usar a configuração padrão da
distribuição e aguardar bases oficiais atualizadas; qualquer ausência de
base, erro ou detecção falha a inspeção. Não interfere no bloqueio Defender
nem libera artefatos. Não houve mudança no código do aplicativo.

## Resultado independente ClamAV — 29/12/2026

A [execução 52549902765](https://github.com/SrTristeSad/Avatar/actions/runs/52549902765),
job 162589211358, concluiu todas as etapas com sucesso. O serviço oficial
atualizou as bases main (63), daily (28225) e bytecode (339) no mesmo dia.
O aviso NotifyClamd se refere à ausência de configuração do daemon clamd;
a inspeção foi feita pelo programa independente clamscan, que carregou as
bases oficiais e concluiu normalmente. O SHA-256 do EXE histórico foi
confirmado antes da análise. ClamAV 1.5.5 registrou 3.628.216 assinaturas,
6 arquivos examinados e 0 arquivos infectados. Cada arquivo, inclusive
AvatarStudio.exe, recebeu resultado OK. Nenhum arquivo foi executado.

Esse resultado independente não resolve a divergência com o Defender do
usuário, nem substitui a análise da Microsoft ou o teste em Windows 10.
O incidente permanece aberto e a publicação de binários bloqueada.
