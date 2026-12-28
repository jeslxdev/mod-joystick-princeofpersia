# Controle de Xbox para Prince of Persia: The Sands of Time (PC/Steam)

Mod que faz o controle de Xbox funcionar no jogo, com movimento e câmera analógicos. Serve qualquer controle compatível com XInput, por cabo, adaptador ou Bluetooth.

O jogo já tem suporte analógico a joystick, mas só conhece dois modelos antigos. O mod é uma `dinput8.dll` que fica na pasta do jogo, apresenta a ele um desses modelos e preenche os dados com o controle de Xbox. Nenhum arquivo do jogo é alterado.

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

## Se não funcionar

- **Nada responde:** confirme que o Windows vê o controle (Win+R, `joy.cpl`). Se ele aparece lá, coloque `Log=1` no `PopXboxPad.ini`, abra o jogo e veja o `PopXboxPad.log` na pasta do jogo. A linha `controle em uso: slot N` indica que o controle foi encontrado.
- **Só os menus respondem:** nas opções de controles do jogo, restaure o padrão. Um perfil salvo sem o mod não tem nada mapeado para o controle. O mod corrige isso sozinho, mas só quando não há nenhum botão de controle no perfil.
- **Só o jogo responde, os menus não:** o executável é outra versão. O suporte nos menus e a correção do perfil valem para o `POP.EXE` v181 da Steam.

## Limites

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

Os testes não substituem jogar com um controle de verdade: esta versão ainda não foi conferida assim.
