# Avatar Studio Native

Editor de avatares C++20 com interface nativa Win32 para Windows x64. Baixe o
[ZIP portátil mais recente pelo GitHub Actions](https://github.com/SrTristeSad/Avatar/actions/workflows/native-windows.yml),
extraia-o e execute `AvatarStudio.exe`. O aplicativo solicita a pasta do acervo
privado de artes; nenhum arquivo artístico é distribuído neste repositório.

O aplicativo não depende de Lua ou LÖVE. A implementação antiga em Lua e seus
testes foram removidos; formatos de projeto legados continuam documentados e
podem ser importados pelo aplicativo nativo.

- [Compilação, testes e documentação técnica](engine/README.md)
- [Instruções para o pacote portátil Windows](engine/PORTABLE-WINDOWS.txt)
- [Auditoria da migração para C++](engine/AUDITORIA.md)

Para compilar no Windows, consulte as instruções de CMake e vcpkg no README
técnico. O workflow de build executa os testes nativos antes de publicar o
artefato portátil.
