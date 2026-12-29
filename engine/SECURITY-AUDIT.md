# Auditoria de segurança — incidente Avatar Studio 0.28.3

**Estado: distribuição suspensa até verificação.** O alerta do Microsoft Defender
`Trojan:Win32/Sabsik.FL.A!ml` é grave e a captura mostra correção incompleta.
Não executar, restaurar da quarentena ou excluir o programa das proteções.
A origem/classificação da detecção ainda não foi estabelecida.

## Evidência verificada

- Compilação original: [GitHub Actions, execução 52475758932](https://github.com/SrTristeSad/Avatar/actions/runs/52475758932), job 162337975241, commit c066d1156348c671c695feab15958c9bfbceacbe.
- Artefato original: 18124254531. SHA-256 do EXE avulso, do EXE dentro do ZIP e do log de compilação: `d12bd2a821de1e505140a91eed3e3d5be93034ab54e799a479972d4cda9adaf9`.
- SHA-256 do ZIP original: `16a1c53cf08f0086cf97d7338f4468503b869b1ca4048eaa4d3232acf35919ff`.
- Arquivo PE32+ x64, GUI, 1.317.888 bytes; oito seções convencionais, seção de código somente leitura, sem certificado Authenticode incorporado. ASLR e DEP sinalizados.
- ZIP contém apenas o EXE, a auditoria funcional, instruções e três arquivos de licença.
- Dependências confirmadas no log: libpng 1.6.59 e zlib 1.4 com vínculo estático via vcpkg. Compilação Windows com MSVC e 26 testes funcionais aprovados; testes não equivalem a análise de malware.
- Inspeção de importações PE e de chamadas do código-fonte nativo: interfaces Win32, desenho, arquivos e runtime C++; não foi identificado código de rede, instalação de serviço ou injeção de processo nessa revisão inicial. Essa observação não exclui malware, vulnerabilidades ou adulteração da cadeia de compilação.
- A compilação original não tinha etapa de antivírus. Não se conclui que a falta de assinatura ou qualquer chamada específica seja a causa do alerta.

## Correções de segurança sem mudança funcional

- Validar o destino existente como diretório no comando de abrir pasta de exportação.
- Aplicar limites já existentes de campos, pontos e segmentos durante análise de projetos, em vez de acumular todos os campos antes de verificar.
- Acrescentar regressões para destinos ausentes/arquivos e excesso de campos.
- Fixar revisões das duas GitHub Actions usadas na compilação original e não persistir credenciais do checkout.
- Verificar o pacote com Microsoft Defender ativo e inteligência recente antes de enviar artefatos de distribuição. Se a inspeção falhar, a publicação não acontece.
- Workflow separado solicita inspeção do EXE original, conferindo o hash acima e sem executar o arquivo.

## Pendências

- Verificação do EXE original com Microsoft Defender e investigação pelo fabricante.
- Validar as regressões Win32 no CI. O ambiente local não dispõe de Windows nem de um mecanismo Defender.
- O pipeline usa a versão de vcpkg fornecida pela imagem do runner; a compilação não é demonstradamente reproduzível byte a byte.
- Assinatura de distribuição exige identidade/certificado próprio do mantenedor. Não foi aplicada assinatura.
- A liberação dos binários ao usuário fica pendente até o alerta ser esclarecido; não se muda um binário para contornar a detecção.

Portal oficial para análise do arquivo original: https://www.microsoft.com/en-us/wdsi/filesubmission
Histórico de proteção: https://support.microsoft.com/pt-br/windows/security/windows-security/protection-history-in-the-windows-security-app
