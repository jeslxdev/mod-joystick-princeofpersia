# Controle de Xbox para Prince of Persia: The Sands of Time (PC/Steam)

Mod que faz o controle de Xbox funcionar no jogo, com movimento e câmera analógicos. Serve qualquer controle compatível com XInput, por cabo, adaptador ou Bluetooth.

O jogo já tem suporte analógico a joystick, mas só conhece dois modelos antigos. O mod é uma `dinput8.dll` que fica na pasta do jogo, apresenta a ele um desses modelos e preenche os dados com o controle de Xbox. Ela também troca as teclas por ícones do controle nos textos, melhora a imagem, trava o jogo em 60 fps e traz textos e legendas em português do Brasil. Nenhum arquivo do jogo é alterado.

## Instalar

1. Feche o jogo.
2. Copie `dinput8.dll` e `PopXboxPad.ini`, da pasta [`dist`](dist), para a pasta do jogo (a que tem o `POP.EXE`). No Steam: botão direito no jogo → Gerenciar → Explorar arquivos locais.
3. Ligue o controle e abra o jogo pelo Steam.

Para desinstalar, apague esses dois arquivos.

## Controles

| Controle | No jogo |
|---|---|
| Analógico esquerdo | Andar e correr |
| Analógico direito | Câmera |
| A | Pular |
| B | Cancelar |
| X | Espada |
| Y | Adaga |
| LT | Rebobinar o tempo |
| RT | Especial |
| LB | Visão alternativa |
| RB ou clique do analógico direito | Olhar em primeira pessoa |
| Start | Menu |

Nos menus, o analógico esquerdo ou o direcional move o cursor, A clica e B ou Start equivalem a Esc.

Os botões, a zona morta, a sensibilidade e a inversão da câmera são configurados no `PopXboxPad.ini`. Reinicie o jogo depois de editar.

## Imagem

Tudo isto se ajusta na seção `[Imagem]` do `PopXboxPad.ini`:

| Opção | O que faz | Padrão |
|---|---|---|
| `Icones` | Ícones do controle no lugar das teclas nos textos de ajuda. Voltam a ser teclas quando se usa o teclado | 1 |
| `Resolucao` | Usa a resolução do monitor. `jogo` mantém a do menu | auto |
| `CampoDeVisao` | Em tela larga, mostra mais dos lados em vez de cortar em cima e embaixo | 1 |
| `Anisotropico` | Nitidez das texturas vistas de lado | 16 |
| `SuavizarSerrilhado` | Suaviza as bordas | 1 |
| `Nitidez`, `Vivacidade`, `Contraste` | Ajustes finos da imagem, em % | 40, 15, 10 |
| `TravaFPS` | Quadros por segundo. Acima de 60 a física do jogo falha | 60 |

Os ícones seguem os botões escolhidos no ini e na tela de controles do jogo. `Ativo=0` nessa seção desliga toda a parte de imagem sem afetar o controle. A parte de imagem só funciona no `POP.EXE` v181 da Steam.

## Português

O jogo não tem português. O mod troca os textos na hora em que o jogo os lê, sem mudar nenhum arquivo do jogo: menus, mensagens, dicas, nomes dos pontos de salvamento e dos controles. O idioma do jogo precisa ser o inglês.

| Opção em `[Idioma]` | O que faz | Padrão |
|---|---|---|
| `Traducao` | Textos e menus em português do Brasil | 1 |
| `Legendas` | Legendas para as falas e os filmes | 1 |
| `TamanhoLegendas` | Tamanho das legendas, em % | 100 |
| `FundoLegendas` | Faixa escura atrás das legendas | 1 |

O jogo não traz legendas. As do mod foram feitas a partir do áudio em inglês, com transcrição automática e tradução para o português: 1.062 linhas para as falas e as cenas e 114 para os filmes. Algumas podem ter erros, principalmente nos trechos com música alta. Para corrigir uma, edite `textos/legendas.json` (início e fim em segundos e o texto), rode `python textos/legendas.py` e compile de novo.

`src/traducao.h` guarda só um código de cada texto original e a tradução. O áudio e os textos originais não estão neste repositório.

## Se não funcionar

- **Nada responde:** confirme que o Windows vê o controle (Win+R, `joy.cpl`). Se ele aparece lá, coloque `Log=1` no `PopXboxPad.ini`, abra o jogo e veja o `PopXboxPad.log` na pasta do jogo. A linha `controle em uso: slot N` indica que o controle foi encontrado.
- **Só os menus respondem:** nas opções de controles do jogo, restaure o padrão. Um perfil salvo sem o mod não tem nada mapeado para o controle. O mod corrige isso sozinho, mas só quando não há nenhum botão de controle no perfil.
- **Só o jogo responde, os menus não:** o executável é outra versão. O suporte nos menus e a correção do perfil valem para o `POP.EXE` v181 da Steam.

- **O jogo não abre ou a imagem fica estranha:** coloque `Ativo=0` em `[Imagem]`. Se resolver, volte para 1 e desligue as opções uma a uma.

## Limites

- A tela de controles do jogo continua mostrando os nomes dos botões por escrito.

- Digitar o nome de um perfil novo exige teclado.
- B e Start só fecham telas que têm "Voltar" ou "Continuar", como a tecla Esc.
- Sem vibração.
- Outros controles ficam ocultos para o jogo. Use `OutrosControles=1` para mostrá-los.

## Compilar

Requer o [Zig](https://ziglang.org), no PATH ou via `pip install ziglang`.

```powershell
.\build.ps1
```

## Testes

```powershell
.\tests\run.ps1 -Perfil "C:\...\Profiles\NOME\Profile.DAT"
```

- `harness` usa a DLL como um programa DirectInput comum, com um XInput falso no lugar do controle.
- `uptime` repete o anterior simulando o Windows ligado há mais de 25 dias.
- `popinput` carrega o `POP.EXE` instalado na memória, sem abrir o jogo, e executa as rotinas de input dele contra a DLL: ações, eixos, menus, tela de controles e carregamento de perfil. É preciso ter o jogo e um perfil criado com o mod.

- `popvideo`, `ritmo` e `recusa` usam as rotinas de texto e câmera do `POP.EXE` e um Direct3D em janela oculta para conferir os ícones, a resolução, os filtros e os 60 fps.

Depois de mudar um arquivo `.hlsl`, rode `python src/shaders/build.py`.

Os testes não substituem jogar com um controle de verdade: esta versão ainda não foi conferida assim.
