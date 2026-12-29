# Avatar Studio Native — 0.28.3

Editor de avatares em C++20, com motor raster de pintura e composição e interface nativa Win32 para Windows 10 x64.

A versão anterior, em Lua/LÖVE, foi retirada da árvore ativa da branch `main`. O código original, shader, testes e documentação antiga permanecem no [histórico do Git](https://github.com/SrTristeSad/Avatar/tree/5ffa919f6b0c27e86244d775ccbecec7a518f9fc). A implementação atual não depende de Lua nem de LÖVE.

## Estrutura

- `engine/src/`: motor C++ de pintura, composição, materiais, efeitos e projetos.
- `engine/include/`: interfaces e cabeçalhos C++.
- `engine/desktop/`: interface nativa Win32.
- `engine/tests/`: testes do motor e da migração.
- `CMakeLists.txt` e `build-native.bat`: configuração de compilação nativa.
- `engine/third_party/`: componentes de terceiros e suas licenças.

## Artes

O acervo artístico é privado e não está versionado neste repositório. O editor usa os catálogos `assets/Retrato/` e `assets/corpo_inteiro/`. Consulte as instruções do pacote nativo para localizar e carregar o acervo.

## Documentação

- [Motor e interface C++](engine/README.md)
- [Auditoria da migração](engine/AUDITORIA.md)
- [Instruções para Windows](engine/PORTABLE-WINDOWS.txt)
- [Fluxo de compilação e testes no Windows](https://github.com/SrTristeSad/Avatar/actions/workflows/native-windows.yml)
- [Registro do incidente de segurança da versão 0.28.3](.github/SECURITY-INCIDENT-0283.md)

As referências à implementação Lua nos documentos do motor descrevem etapas históricas da migração e compatibilidade com os projetos antigos; não indicam dependência de execução da versão Lua.
