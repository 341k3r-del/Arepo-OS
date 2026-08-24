# Cartão microSD

Copie o conteúdo de `sd-card` para a raiz de um cartão compatível. A estrutura incluída é:

```text
MiniOS/
└── assets/
    └── icons/
        ├── calendar.png
        ├── sound.png
        └── weather.png
```

O sistema também utiliza o SD para imagens recebidas, arquivos do usuário e sinais IR aprendidos.

## Recomendações

- desligue o ESP32 antes de inserir ou retirar o cartão;
- use FAT32 quando aplicável ao cartão;
- mantenha os nomes e a capitalização das pastas;
- não remova os ícones enquanto o sistema estiver ligado;
- faça backup dos sinais IR e das imagens antes de formatar.

Na inicialização, o Arepo OS tenta montar o cartão antes do carregamento dos PNGs. Se o SD falhar, consulte [TROUBLESHOOTING.md](TROUBLESHOOTING.md).

