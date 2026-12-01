# Entrevista da montagem da aventura

Respostas do Maker às perguntas da entrevista (painel da Mesa, perguntas #1 a #17, em 2026-11-30), a partir
do levantamento em `docs/relatorios/levantamento-2026-11-30.md`. Uma seção por livro ou seção de regras.
O Escriba parte deste arquivo na montagem.

> **Decisão que muda quase tudo (pergunta #8, confirmada pelo Maker na conversa):** o app vai ser
> **reescrito já em C++ com Qt Quick**, seguindo à risca as habilidades `omarchy` e `omarchy-app`
> (qmake6 e make, um binário só, tema do Omarchy ao vivo, instalado como pacote do Arch). Antes da reescrita,
> o arquiteto faz um plano da migração, que o Maker aprova. Os documentos que dependem da tecnologia
> (Mapa do Mundo, arquitetura, testes, comandos do CLAUDE.md, tecnologias) esperam esse plano.
> As respostas marcadas com **[Python]** valem para o código de hoje e serão refeitas para C++ conforme o plano.

## Geral (vale para todos os documentos)

- **Idioma (#1):** tudo em inglês, como o README. Inclui os documentos novos, as regras, as seções novas do
  README e o próprio `CLAUDE.md` (#17: traduzir para o inglês).
- **Público (#2):** qualquer Hyprland com configuração em Lua, com o Omarchy como caso principal. Toda
  mudança precisa continuar funcionando sem o Omarchy.
- **Dependências (#10):** nada novo sem a aprovação do Maker. **[Python]** a lógica fica só com a biblioteca
  padrão. Na reescrita, o plano do arquiteto propõe as dependências, e o Maker aprova.

## Livro da Aventura (README.md)

- **Principais funcionalidades (#3):** estas cinco:
  1. Arrastar os monitores, e as bordas se encaixam.
  2. Ajustar resolução, escala e rotação sem abrir buracos entre as telas.
  3. Escolher o monitor de cada workspace, ou deixar isso com o Omarchy.
  4. Testar com Apply antes de Save.
  5. Avisos e bloqueios para telas sobrepostas ou soltas.
- **Fora do escopo (#4):** "nunca" é só escrever o formato antigo de configuração (`hyprland.conf`,
  hyprlang). Todo o resto que o README lista como limitação é "depois" e vai para o Plano de Campanha:
  espelhar telas, VRR, profundidade de cor e HDR, workspaces com nome e especiais, arranjos salvos por
  conjunto de monitores.
- **Tecnologias (#5, #8):** **[Python]** Python 3.10 ou mais novo, GTK 4 e PyGObject. Depois da reescrita:
  C++ com Qt Quick, qmake6 e make, pacote do Arch (conforme o plano aprovado).

## Regras gerais (CLAUDE.md)

- **Comandos (#6):** **[Python]** corrigir os três, por proposta de regra (propostas #4 a #6 da Mesa):
  - Build: `python3 -m py_compile hypr_displays_core.py hypr-displays`
  - Testes: `python3 -m unittest discover -s tests -v`
  - Rodar: `./hypr-displays`
- **Tradução (#17):** o `CLAUDE.md` passa para o inglês.
- **Habilidade do Omarchy (#8):** valem as duas, à risca: `omarchy` (configuração da máquina: editar só em
  `~/.config`, nunca em `/usr/share/omarchy`, cópia de segurança antes de editar, validar com
  `hyprctl reload` e `hyprctl configerrors`) e `omarchy-app` (como o app é construído).

## Leis do Reino (.claude/settings.json)

- **Permissões (#11):** usar as três listas propostas no levantamento:
  - Pode sem perguntar: rodar os testes, compilar, ver a versão do app, `git status`, `git diff`, `git log`,
    `hyprctl monitors` e `hyprctl configerrors`.
  - Nunca: editar `/usr/share/omarchy/` e `git push --force`.
  - Sempre pergunta: `hyprctl eval`, `hyprctl reload`, rodar o instalador, editar `~/.config/hypr/`,
    `git commit` e `git push`.
- **Arquivos do sistema:** tudo fora da pasta do projeto, incluindo `~/.config` e `~/.local`.
- Os comandos de teste e compilação liberados acompanham a tecnologia (hoje Python; depois, o que o plano
  definir).

## Plano de Campanha

- **Objetivo e próximos passos (#12):** o Maker segue as sugestões do Mestre: (a) lançar a 0.2.0 com o que
  já foi feito; (b) ao desligar um monitor do meio, reposicionar os outros; (c) arranjos salvos por conjunto
  de monitores (dock e só notebook). Depois: espelhar telas, VRR e HDR, workspaces com nome.
- **Reescrita em C++ com Qt (#8):** é a prioridade, conforme o plano do arquiteto. A ordem entre a reescrita e
  os itens (a), (b) e (c) sai desse plano.

## Arquitetura do código (.claude/rules/arquitetura.md)

- Espera o plano da reescrita. **[Python]** hoje: lógica em `hypr_displays_core.py`, sem GTK nem `hyprctl`;
  a janela em `hypr-displays` só chama a lógica.

## Testes (.claude/rules/testes.md)

- **Alcance da regra "nada sem teste" (#7):** teste obrigatório para a lógica. A janela e o instalador ficam
  o mais simples possível, só chamando a lógica, e ganham teste quando der. Vale também depois da
  reescrita; a ferramenta de teste sai do plano.

## Layout das telas (.claude/rules/layout.md)

- **Padrão visual (#9):** cores do tema (no Qt, o tema do Omarchy ao vivo, como pede a `omarchy-app`),
  textos em inglês, atalhos básicos (salvar, aplicar, recarregar) e mensagem clara em toda falha.

## Como o Mestre trabalha (.claude/rules/mestre.md)

- **Seção (#15):** sim, com estes pontos:
  - Responder ao Maker em português na tela do Mestre.
  - Pedir o ok do Maker antes de todo push.
  - Revisar cada missão contra o critério antes de aprovar.
  - Dar a missão nova a quem já trabalhou no assunto (a Bryndis no código, a Elowen nos documentos).
- **Entrega (#13):** por enquanto, direto na `main`, sem pull request. O Maker testa na própria máquina.
- **Commits (#14):** frases em inglês sem prefixo, como no histórico (não Conventional Commits).
- **Arquivos da Mesa (#16):** as habilidades da Mesa em `.claude/skills/` ficam fora do repositório, como os
  agentes.

## Plano da reescrita (perguntas #18 a #26, sobre `docs/planos/reescrita-cpp-qt.md`)

- **#18 Versões:** lançar a 0.2.0 em Python agora; a versão em C++ sai como 0.3.0.
- **#19 Idioma da janela:** entregar inglês e português do Brasil já na reescrita (segue o idioma do Omarchy).
- **#20 Nome interno da janela:** mudar para `hypr-displays` e avisar no CHANGELOG.
- **#21 Atalhos:** tudo o que a `omarchy-app` pede (`?`, `Q`, Espaço = Apply, desfazer e refazer), com o
  desfazer numa etapa separada.
- **#22 Cópias de segurança:** guardar as 5 últimas feitas pelo app e apagar as mais antigas.
- **#23 Comandos para agentes:** depois; a reescrita faz só o que o app já faz.
- **#24 Regra do GitHub:** o Maker ajusta os testes exigidos na etapa 14.
- **#25 Dependência do hyprland:** o pacote não exige `hyprland`; a janela avisa quando ele não está rodando.
- **#26 Publicação:** só instalação local por enquanto; decidir o AUR depois da 0.3.0.

## Plano dos arranjos por conjunto de monitores (perguntas #28 a #32, sobre `docs/planos/arranjos-por-conjunto.md`)

- **#28 Onde guardar (Q1):** dentro do `monitors.lua`, no trecho do app (S1).
- **#29 Número de série (Q2):** marca, modelo **e número de série** (não a recomendada). O serial é gravado no
  `monitors.lua`, mas nunca aparece na janela. Exceção à regra B1/A7 do plano, que precisa ser reescrita.
- **#30 Testar o Lua (Q3):** usar o `lua` só nos testes (`bin/test` e CI), fora do `PKGBUILD`.
- **#31 Nomes (Q4):** sem nome; cada arranjo aparece pelos monitores dele.
- **#32 Tampa fechada (Q5):** com o Omarchy cuidando da tampa, o app não liga nem desliga a tela do notebook.
