# Como contribuir

1. Abra uma issue descrevendo hardware, versão e comportamento observado.
2. Crie uma branch a partir da versão atual.
3. Mantenha a pinagem centralizada em `arepo_board.h`.
4. Evite redesenhos de tela inteira e operações bloqueantes no loop principal.
5. Não inclua credenciais, `local.properties`, caches ou binários compilados no commit.
6. Compile e registre os resultados; depois valide no hardware real.

Alterações no firmware devem preservar os módulos não relacionados. Mudanças grandes devem ser divididas em etapas verificáveis, com caminho de retorno claro.

Ao enviar uma contribuição, você concorda que ela seja disponibilizada sob a Apache License 2.0, salvo acordo escrito em contrário.

