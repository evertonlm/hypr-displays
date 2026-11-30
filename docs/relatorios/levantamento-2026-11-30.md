# Levantamento: hypr-displays comparado com o tipo Desenvolvimento

- **Data:** 2026-11-30
- **Base:** `main`, commit `bb52957`
- **Tipo:** Desenvolvimento, versão 1. Pela Mesa (`mesa tipo`): 2 de 9 prontos, faltam 7.
- **Nada foi movido, apagado ou editado.** Este relatório é o único arquivo novo.
- **Respostas do Maker:** chegaram depois do levantamento e ficam em [`docs/montagem/entrevista.md`](../montagem/entrevista.md). Onde este relatório diz "só o Maker" ou pergunta algo já respondido, vale a entrevista.

## Resumo

- O README e o código respondem quase tudo sobre **o que o projeto faz, as partes dele e os testes**.
- Só o Maker responde sobre **próximos passos, fora do escopo definitivo, permissões, padrão visual e jeito de trabalhar**.
- O `CLAUDE.md` aparece como pronto, mas os comandos de testes e de execução estão errados (ver [divergências](#divergências-entre-o-claudemd-e-o-código)).

| Item do tipo | Arquivo | Situação | Quanto o projeto já responde |
| --- | --- | --- | --- |
| Livro da Aventura | `README.md` | readequa | Muito |
| Regras gerais | `CLAUDE.md` | readequa | Pronto para a Mesa, com erros |
| Leis do Reino | `.claude/settings.json` | falta | Pouco |
| Mapa do Mundo | `docs/ARCHITECTURE.md` | falta | Quase tudo |
| Plano de Campanha | `ROADMAP.md` | falta | Só o que já está pronto |
| Arquitetura do código | `.claude/rules/arquitetura.md` | falta | Muito |
| Testes | `.claude/rules/testes.md` | falta | Quase tudo |
| Layout das telas | `.claude/rules/layout.md` | falta | O que o código faz, não o padrão desejado |
| Como o Mestre trabalha | `.claude/rules/mestre.md` | falta | Pouco |

## Reaproveita

Serve como está:

- **Classes e habilidades sugeridas pelo tipo:** as seis classes (arquiteto, tester, revisor, depurador, escriba, auditor) e as duas habilidades (`mesa-commit-padrao`, `mesa-onde-paramos`) já estão em `.claude/`. A regra de commit tem um conflito com o histórico (ver [Como o Mestre trabalha](#como-o-mestre-trabalha-clauderulesmestremd)).
- **Dentro do README**, as seções que respondem aos livros: apresentação (linhas 5–10), *Why* (14–19), *Features* (21–35), *How it saves* (80–105), *Limitations* (107–112) e *Development* (114–129). As ressalvas estão em [outras coisas vistas](#outras-coisas-vistas).

## Readequa

### Livro da Aventura (`README.md`)

O modelo do tipo tem os títulos `O que faz`, `Fora do escopo`, `Como rodar` e `Tecnologias`. O README é em inglês, usa outros títulos, e as seções novas também vão em inglês. Não confirmei se a Mesa reconhece títulos em inglês: vale testar ao montar a primeira seção.

#### Principais funcionalidades

**Já se sabe:**

| Funcionalidade | Origem |
| --- | --- |
| Arrastar monitores num desenho, com encaixe nas bordas | `README.md:23-24`, `hypr_displays_core.py:216-231` |
| Por monitor: ligar/desligar, resolução e taxa, escala, rotação | `README.md:25`, `hypr-displays:95-109` |
| Escolher o monitor dos workspaces 1–10 | `README.md:26`, `hypr-displays:175-193` |
| Com o gerenciador de workspaces por monitor do Omarchy ativo, não mexer nos workspaces | `README.md:27-28`, `hypr-displays:36-44,135-142` |
| Bloquear sobreposição e avisar sobre tela que não encosta em nenhuma outra | `hypr_displays_core.py:94-106`, `hypr-displays:316,325` |
| Ao mudar escala, resolução ou rotação, as telas ao redor acompanham (ainda não lançado) | `CHANGELOG.md:3-7`, `hypr_displays_core.py:119-213`. Não está no README |
| *Apply*: muda só a sessão atual | `README.md:31`, `hypr-displays:315-322` |
| *Save*: grava o bloco em `monitors.lua`, recarrega o Hyprland e mostra erros | `README.md:32-34,80-99`, `hypr-displays:324-342` |
| Não deixa desligar o último monitor ligado | `README.md:35`, `hypr-displays:199-202` |
| Não mostra o número de série do monitor | `CHANGELOG.md:17`, `hypr_displays_core.py:31-32` |

**Só o Maker:** quais dessas são as principais (o modelo pede poucas).

#### Fora do escopo

**Já se sabe:** as limitações de hoje, em `README.md:107-112`:

- só aparecem os monitores que o Hyprland enxerga (`hyprctl monitors all`);
- só workspaces 1–10, sem workspaces nomeados ou especiais;
- sem espelhamento, VRR, profundidade de cor ou HDR;
- sem layouts salvos por conjunto de monitores.

O README também diz que o app existe para a configuração em Lua, e que o formato antigo (`hyprland.conf`) não é lido por ela (`README.md:14-19`).

**Só o Maker:** limitação não é o mesmo que fora do escopo. O README diz "yet" (ainda) para espelhamento, VRR, cor e HDR. Qual item nunca vai entrar, e qual é só futuro?

#### Comando para rodar

**Já se sabe:**

| Para | Comando | Origem |
| --- | --- | --- |
| Rodar do repositório | `./hypr-displays` | executável com `main()` em `hypr-displays:358-359` |
| Instalar por cópia | `./install.sh` | `README.md:53`, `install.sh:35-40` |
| Instalar por link (desenvolvimento) | `./install.sh --link` | `README.md:54,133`, `install.sh:33-34` |
| Rodar depois de instalado | `hypr-displays` | `install.sh:44`, `hypr-displays.desktop:4` |
| Ver a versão, sem GTK nem Hyprland | `./hypr-displays --version` | `hypr-displays:48-50` |
| Gravar noutro arquivo | `HYPR_DISPLAYS_CONFIG=~/.config/hypr/displays.lua hypr-displays` | `README.md:101-105`, `hypr-displays:21` |
| Desinstalar | `./install.sh --uninstall` | `README.md:57`, `install.sh:16-20` |

O README não mostra como rodar direto do repositório. Rodar o app precisa de uma sessão do Hyprland: ao abrir, ele chama `hyprctl` (`hypr-displays:133-141`).

**Só o Maker:** nada obrigatório. Basta confirmar qual comando vai no livro.

#### Tecnologias

**Já se sabe:**

- Python 3 (`hypr-displays:1`; a CI testa 3.10, 3.12 e 3.13, em `.github/workflows/tests.yml:12`).
- GTK 4 via PyGObject, com o desenho feito em Cairo (`hypr-displays:52-56,242-272`).
- Hyprland com configuração em Lua, 0.56+; o README diz "tested on 0.56.2" (`README.md:6-7,39`).
- `hyprctl` para ler e aplicar (`hypr-displays:27-33`).
- Bash no instalador (`install.sh`), `unittest` nos testes e GitHub Actions na CI.
- Licença MIT (`LICENSE`, `README.md:136-138`).

**Só o Maker:** qual é a versão mínima do Python. Nenhum arquivo declara.

### Regras gerais (`CLAUDE.md`)

A Mesa marca como pronto, mas precisa de correção:

- comandos errados nas linhas 9–11;
- `Convenções` (linha 14) e `Mais contexto` (linha 22) ainda com "(a preencher)".

Detalhes em [divergências](#divergências-entre-o-claudemd-e-o-código). Já há material para as duas seções vazias:

- **Convenções:** lógica nova vai em `hypr_displays_core.py`, com teste antes (`README.md:129`); o core não usa GTK nem `hyprctl` (`hypr_displays_core.py:1`); os textos da tela, os comentários e o README são em inglês (no código e no `README.md`).
- **Mais contexto:** `README.md` e `CHANGELOG.md`; depois, o Mapa do Mundo e o Plano de Campanha.

## Falta

### Leis do Reino (`.claude/settings.json`)

O arquivo não existe. O modelo pede o que o agente pode fazer sem perguntar e o que nunca pode fazer.

**Já se sabe:**

- "Nunca modifique arquivos do sistema diretamente sem autorização" (`CLAUDE.md:17`).
- O app grava em `~/.config/hypr/monitors.lua` (`hypr-displays:21,324-337`); o instalador grava em `~/.local/bin` e `~/.local/share` (`install.sh:10-13,32-41`).
- `hyprctl eval` e `hyprctl reload` mudam a sessão de quem está usando (`hypr-displays:319,338`).
- A skill `omarchy` proíbe editar `/usr/share/omarchy/` e pede cópia de segurança antes de editar configuração.
- No GitHub, a `main` tem regra que pede pull request e os três testes da CI, e bloqueia apagar a branch e forçar o push (consulta `gh api repos/evertonlm/hypr-displays/rules/branches/main`; não está em arquivo do repositório). Não há pull request no repositório (`gh pr list --state all` vazio).

**Candidatas**, para o Maker decidir:

| Lista | Candidatas |
| --- | --- |
| Pode sem perguntar | `Bash(python3 -m unittest discover:*)`, `Bash(python3 -m py_compile:*)`, `Bash(bash -n install.sh)`, `Bash(./hypr-displays --version)`, `Bash(git status:*)`, `Bash(git diff:*)`, `Bash(git log:*)`, `Bash(hyprctl monitors:*)`, `Bash(hyprctl configerrors)` |
| Nunca | `Edit(//usr/share/omarchy/**)`, `Bash(git push --force:*)` |
| Continua perguntando | `hyprctl eval`, `hyprctl reload`, `./install.sh`, editar `~/.config/hypr/`, `git commit`, `git push` |

**Só o Maker:** o que libera, o que proíbe, e se agente pode mexer na configuração real dos monitores.

### Mapa do Mundo (`docs/ARCHITECTURE.md`)

**Partes** (já se sabe):

| Parte | Papel | Origem |
| --- | --- | --- |
| `hypr-displays` | Janela GTK 4 e chamadas ao `hyprctl` | `README.md:117`, `hypr-displays:1-8` |
| `hypr_displays_core.py` | Lógica do layout, sem GTK: encaixe, sobreposição, reposicionamento, mapa de workspaces, saída Lua e bloco do arquivo | `README.md:118` (não cita reposicionamento nem workspaces), `hypr_displays_core.py:26-285` |
| `tests/` | Testes com `unittest`; `fixtures/monitors.json` imita o `hyprctl` | `README.md:119`, `tests/` |
| `install.sh` | Instala, linka ou desinstala | `install.sh:1-6` |
| `hypr-displays.desktop` | Entrada no lançador de apps | `hypr-displays.desktop`, `install.sh:41` |
| `.github/workflows/tests.yml` | CI: testes e sintaxe do instalador | `tests.yml:3-19` |
| `docs/` | Captura de tela do README | `README.md:12` |

**Fluxo principal** (lido no código):

- Abrir: `hyprctl monitors all -j` → `core.Monitor` → detecta o gerenciador do Omarchy → `core.initial_ws_map` (se o app cuida dos workspaces) → desenho e painel (`hypr-displays:132-146`).
- Arrastar e salvar: `core.snap` → `core.normalize` → `core.layout_problems` → `core.lua_lines` → `core.make_block` → `core.replace_block` → arquivo temporário renomeado sobre `monitors.lua` → `hyprctl reload` → `hyprctl configerrors` → `core.workspace_moves` (`hypr-displays:293-342`).

**Onde achar** (já se sabe): regras de posição em `hypr_displays_core.py:68-231`; formato do bloco salvo em `:251-285` e `README.md:80-99`; tela em `hypr-displays:58-355`; testes em `tests/test_core.py` (por assunto, uma classe cada) e `tests/test_cli.py`.

**Só o Maker:** nada obrigatório. Dá para escrever só com o código.

### Plano de Campanha (`ROADMAP.md`)

**Já pronto:**

- 0.1.0, de 2026-10-09, tag `v0.1.0`: arrastar com encaixe; resolução, taxa, escala, rotação e ligar/desligar; workspaces 1–10; *Apply* e *Save*; sem número de série; testes na CI (`CHANGELOG.md:9-18`).
- Ainda sem versão: reposicionamento das telas ao mudar o tamanho (`CHANGELOG.md:3-7`, commit `6907aae`).
- Respeito ao gerenciador de workspaces do Omarchy (commit `fbacba3`, de 2026-11-24). Está no README, mas **não está no `CHANGELOG.md`**.
- A versão no código continua `0.1.0` (`hypr-displays:20`).

**Candidatos a próximas fases** (não são compromisso):

- as quatro limitações do README (`README.md:107-112`);
- desligar um monitor não reposiciona os outros: pode sobrar um vão, que só gera aviso (`hypr-displays:195-212` não chama `core.resize`);
- cobrir com testes o que está em `hypr-displays` (ver divergência 4).

O repositório não tem issues no GitHub (`gh issue list --state all` vazio).

**Só o Maker:** o objetivo da campanha, as fases, a ordem e quando sai a próxima versão.

### Arquitetura do código (`.claude/rules/arquitetura.md`)

**Já se sabe:**

- **Caminhos:** `hypr-displays`, `hypr_displays_core.py`, `install.sh`.
- **Partes:** *Core*, a lógica, que só importa `re` e não conhece GTK nem `hyprctl` (`hypr_displays_core.py:1-3`); *Tela e hyprctl*, que depende do core (`hypr-displays:7,15-18`).
- **Regras:** lógica nova no core, com teste antes (`README.md:129`); GTK só é importado dentro de `main()`, para `--version` rodar sem ele (`hypr-displays:48-56`, `tests/test_cli.py:11-13`); o app acha o core pela própria pasta real, inclusive por link (`hypr-displays:15`, `install.sh:36`); o app só muda o próprio bloco do arquivo, e para se achar um `BEGIN` sem `END` (`hypr_displays_core.py:276-282`); a gravação passa por arquivo temporário (`hypr-displays:334-337`).
- Um arquivo novo `.py` precisa entrar no `install.sh`, que copia dois arquivos pelo nome (`install.sh:37-38`).

**Só o Maker:** se o limite entre core e tela vira regra obrigatória, e se o projeto pode ganhar dependências além de PyGObject e GTK.

### Testes (`.claude/rules/testes.md`)

O projeto tem testes automáticos, então a seção se aplica.

**Já se sabe:**

- **Caminhos:** `tests/**`.
- **Comando:** `python3 -m unittest discover -s tests -v` (`README.md:125`, `tests.yml:18`). Rodei numa cópia do repositório, sem `-v`: 48 testes, todos passaram (Python 3.14.8).
- **Regras observadas:** só `unittest`, sem pacotes extras (`README.md:119`); rodam sem GTK nem Hyprland (`README.md:128`); dados de monitor vêm de `tests/fixtures/monitors.json` ou do auxiliar `mon()` (`tests/test_core.py:14-25`); o número de série da fixture é inventado e há teste para ele não aparecer (`tests/test_core.py:53-55`).
- A CI roda em todo push e pull request, com Python 3.10, 3.12 e 3.13, e confere `bash -n install.sh` (`tests.yml:3-19`).
- Um teste cria e apaga `tests/_link_test/` dentro do repositório, em vez de usar pasta temporária (`tests/test_cli.py:17-26`).

**Só o Maker:** o que a regra "nada sem teste" exige da tela GTK (ver divergência 4).

### Layout das telas (`.claude/rules/layout.md`)

O projeto tem uma janela, então a seção se aplica.

**Já se sabe** (é o que o código faz, não um padrão declarado):

- **Caminho:** `hypr-displays`. Não há arquivo de estilos.
- **Componentes:** GTK 4 puro (`hypr-displays:54-56`).
- **Janela:** "Displays", 1000×640; desenho à esquerda, painel rolável de 320 px à direita; barra com estado e botões *Reload*, *Apply* e *Save* (`hypr-displays:60-127`).
- **Medidas:** margem 12; espaços 6, 8, 10 e 12 (`hypr-displays:69-120`).
- **Cores:** escritas direto na tela: destaque `#3584e4` (`:245`), aviso `#e5a50a` (`:154`), erro `#e01b24` (`:317,326,332`). O texto do desenho usa a cor do tema (`:246`).
- **Botão principal:** *Save*, com `suggested-action` (`:125-126`).
- **Textos:** em inglês, sem tradução. Não há atalhos de teclado declarados.
- **Estados:** o estado inicial da barra explica o que fazer (`:154-155`). Não vi tratamento para falha do `hyprctl` ao abrir nem para lista de monitores vazia (`:133-143`), nem para erro ao gravar o arquivo (`:328-337`). Conclusão por leitura do código; não testei esses casos.

O modelo do tipo diz que cor vem do tema e que toda tela trata vazio, carregando e erro. O código não segue isso hoje.

**Só o Maker:** qual padrão visual quer, e se o app deve seguir o tema, os idiomas e o teclado do Omarchy.

### Como o Mestre trabalha (`.claude/rules/mestre.md`)

Só entra se o Maker quiser combinar regras.

**Já se sabe:**

- Na tela do Mestre, responder sempre em português (memória do projeto, nota `mesa-mestre-responder-em-portugues`).
- A habilidade `mesa-commit-padrao` pede Conventional Commits em português e nenhum push sem pedido. O histórico usa outra forma: frases em inglês sem prefixo (`e7025dc`, `fbacba3`, `6907aae`, `019bc6c`) e uma em português com o prefixo "Regras:" (`bb52957`).

**Só o Maker:** se quer a seção, como o Mestre divide o trabalho e escreve as missões, e qual padrão de commit vale.

## Não entram no tipo

| Documento | Responde a algum livro que falta? |
| --- | --- |
| `CHANGELOG.md` | Em parte: o "já pronto" do Plano de Campanha |
| `LICENSE` | Não (só a licença, em Tecnologias) |
| `docs/screenshot.png` | Em parte: mostra a tela, para o Layout |
| `.claude/agents/mesa-designer-visual.md` | Não |
| `.claude/skills/mesa-duvidas-em-aberto`, `mesa-montar-aventura`, `mesa-universos` | Não |

Não sugiro mover nenhum arquivo. `docs/ARCHITECTURE.md` e `ROADMAP.md` seriam arquivos novos.

## Divergências entre o CLAUDE.md e o código

Comandos conferidos numa cópia do repositório.

| # | `CLAUDE.md` | Diz | O que acontece | Correção sugerida |
| --- | --- | --- | --- | --- |
| 1 | linha 11 | Rodar: `python3 hypr_displays_core.py` | Não faz nada e sai com sucesso: o core não tem ponto de entrada. O app é o executável `hypr-displays` (`hypr-displays:358-359`) | Rodar: `./hypr-displays` |
| 2 | linha 10 | Testes: `python3 -m pytest` | Falha nesta máquina: `No module named pytest`. O projeto usa `unittest` (`README.md:125`, `tests.yml:18`, `tests/test_core.py:4`) | Testes: `python3 -m unittest discover -s tests -v` |
| 3 | linha 9 | Build: `python3 -m py_compile hypr_displays_core.py` | Funciona, mas compila só o core, não o app. A CI não tem esse passo; um erro de sintaxe no app seria pego por `tests/test_cli.py:11-13`, que o executa | Build: `python3 -m py_compile hypr_displays_core.py hypr-displays` (também funciona) |
| 4 | linha 18 | Nunca deixe algo no código sem teste | Em `hypr-displays`, só `--version` e a execução por link têm teste. Sem teste: leitura do `hyprctl`, detecção do Omarchy (`:36-44`), carregar, desenhar, arrastar, *Apply*, *Save* (`:132-342`). `install.sh` só tem checagem de sintaxe | Maker decide: cobrir o que falta ou limitar a regra à lógica, como em `README.md:129` |
| 5 | linha 19 | Sempre considerar a skill do Omarchy | Há duas skills instaladas, e o `CLAUDE.md` não diz qual. Ver a tabela abaixo | Dizer qual skill vale e para quê |
| 6 | linhas 3–4 | Gestor de monitores **para o Omarchy** | Também atende Hyprland puro com Lua (`README.md:5-7,68-72`, `hypr-displays:36-43`) | Maker confirma o público |
| 7 | linha 6 | Stack: Python | Incompleto: também GTK 4, PyGObject, Cairo, Hyprland e Bash | Completar a linha |
| 8 | linha 17 | Nunca modificar arquivos do sistema sem autorização | Não vi contradição: o app só grava quando o usuário clica em *Save*, na pasta dele. A frase não diz o que é "arquivo do sistema" | Maker define se inclui `~/.config` e `~/.local` |

**Projeto comparado com as skills do Omarchy** (instaladas nesta máquina, fora do repositório):

| Skill | Pede | O projeto hoje |
| --- | --- | --- |
| `omarchy` | Editar em `~/.config/`, nunca em `/usr/share/omarchy/` | Segue |
| `omarchy` | Validar com `hyprctl reload` e `hyprctl configerrors` | Segue (`hypr-displays:338-339`) |
| `omarchy` | Cópia de segurança antes de editar configuração | Não faz (`hypr-displays:324-337`) |
| `omarchy-app` | Gravar de forma atômica | Segue (`hypr-displays:334-337`) |
| `omarchy-app` | App em C++ e Qt Quick, instalado como pacote Arch | Python e GTK 4, instalado por `install.sh` |
| `omarchy-app` | Seguir o tema e o idioma; teclado em primeiro lugar | Cor fixa, só inglês, sem atalhos declarados |

A `omarchy-app` se apresenta como guia para criar um app novo. Não sei se o Maker quer aplicá-la a este.

## Outras coisas vistas

Fora do pedido; nada foi alterado.

- `README.md:53` diz que `./install.sh` copia para `~/.local/bin`. Ele copia para `~/.local/share/hypr-displays`, cria um link em `~/.local/bin` e instala o `.desktop` (`install.sh:37-41`).
- `README.md:29` chama sobreposição de aviso. Ela é erro e bloqueia *Apply* e *Save* (`hypr_displays_core.py:101`, `hypr-displays:316,325`).
- `README.md:45` e `install.sh:28` pedem só `python-gobject` e `gtk4`. O app desenha com Cairo, e no Arch o `python-cairo` é dependência opcional do `python-gobject`. É provável que falte esse pacote na lista; não testei sem ele.
- `CHANGELOG.md` não cita o suporte ao gerenciador de workspaces do Omarchy (`fbacba3`).
- *Save* troca o arquivo por um novo (`os.replace`, `hypr-displays:337`). Pelo funcionamento do Python, se `monitors.lua` for um link simbólico, o link vira arquivo comum. Não testei.
- Em `.claude/`, as duas habilidades do tipo (`mesa-commit-padrao`, `mesa-onde-paramos`) aparecem no git como não rastreadas. O `.gitignore` diz que regras e habilidades do projeto são versionadas: falta decidir se entram num commit.

## Perguntas para o Maker

1. **Idioma:** os livros novos e as seções novas do README vão em português ou em inglês, como o README?
2. **Público:** o projeto é para o Omarchy, ou para qualquer Hyprland com configuração em Lua?
3. **Funcionalidades:** quais são as principais para o Livro da Aventura?
4. **Fora do escopo:** o que nunca vai entrar? Espelhamento, VRR, HDR, workspaces nomeados e layouts por conjunto de monitores são "fora" ou "depois"?
5. **Python:** qual é a versão mínima suportada?
6. **Comandos:** posso propor a troca dos três comandos do `CLAUDE.md` pelos das divergências 1 a 3?
7. **Testes:** a regra "nada sem teste" vale para a tela GTK e para o instalador, ou só para a lógica?
8. **Skill do Omarchy:** vale a `omarchy`, a `omarchy-app` ou as duas? A tecnologia continua Python e GTK 4?
9. **Layout:** qual padrão visual a tela deve seguir (tema do Omarchy, idiomas, atalhos, estados de erro)?
10. **Dependências:** o projeto pode usar algo além de PyGObject e GTK 4?
11. **Arquivos do sistema:** o que o agente nunca pode tocar sem autorização? Inclui `~/.config/hypr/` e `~/.local/`?
12. **Permissões:** o que o agente pode fazer sem perguntar, e o que nunca pode fazer?
13. **Próximos passos:** qual é o objetivo do projeto, quais são as fases e quando sai a próxima versão?
14. **Pull request:** as mudanças passam por pull request, como pede a regra do GitHub, ou vão direto na `main`?
15. **Commits:** Conventional Commits em português, como diz a habilidade, ou frases em inglês, como no histórico?
16. **Mestre:** você quer a seção "Como o Mestre trabalha"? Se sim, o que combinar além de responder em português?
17. **Habilidades em `.claude/`:** as duas habilidades não rastreadas devem entrar no repositório?
