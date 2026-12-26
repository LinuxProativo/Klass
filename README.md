<!--suppress HtmlRequiredAltAttribute, CheckImageSize, HtmlDeprecatedAttribute -->
<p align="center">
  <img src="klass.svg" width="280"/>
</p>

<h1 align="center"><strong>Klass - Gerenciador de Pacotes para o Slackware</strong></h1> 

<p align="center">
    <img src="https://img.shields.io/badge/Platform-Slackware-004482?style=flat-square&logo=slackware&logoColor=white"/>
    <img src="https://img.shields.io/badge/Build-CMake%203.27-064F8C?style=flat-square&logo=cmake&logoColor=white"/>
    <img src="https://img.shields.io/badge/Language-C%2B%2B_26-00599C?style=flat-square&logo=cplusplus&logoColor=white"/>
    <img src="https://img.shields.io/github/languages/code-size/LinuxProativo/klass?style=flat-square&logo=paperlessngx&label=Code%20Size"/>
    <img src="https://img.shields.io/github/repo-size/LinuxProativo/klass?style=flat-square&logo=paperlessngx&label=Repo%20Size"/>
    <img src="https://img.shields.io/github/license/LinuxProativo/klass?color=673ab7&label=License&style=flat-square&logo=opensourcehardware&logoColor=white"/>
</p> 

## 🔍 Visão Geral

> VERSÃO STABLE
>
> Próximas versões terão suporte padrão ao Slackware 15 descontinuado e será priorizado o suporte
> ao slackware 16.
> 
> - Suporte inicial ao SlackBuild, o básico já funciona.
> - Suporte experimental a roolback, não é necessariamente downgrade, é reversão para instalação padrão.
> - Recurso de gerar initrd será removido nas versões para Slackware 16.
> - Recurso update-grub já é feito no Current e será removido nas versões para Slackware 16.
>
> **Possíveis recursos para as próximas versões:**
> 
> - Ferramenta de configuração manual de modulos dkms adicionais ao kernel.
> - Ferramenta de configuração de drivers NVIDIA, se necessário.
> - Se possível, implementação de pós-instalação para o VMWare.
> - Opção de proceder com a atualização do sistema logo após o update.
> - Comandos externos para download (wget e aria2c).
> - Menu para atualizar a base de dados sem abrir a interface.
> - Atualização da lista de pacotes na interface via parametro --list-update.
> - Regras avançadas de controle manual (ex: controle manual do pacote).
> - Ferramenta de migração de regras do slackpkg blacklist.
> - Suporte a checksum SHA256SUM.

O **Klass** (Slac**K**ware c**LASS**ification Package Manager) é um gerenciador de
pacotes gráfico desenvolvido em `C++ moderno` utilizando o framework `Qt`. Ele foi
projetado para simplificar a administração de pacotes no **Slackware**, reduzir os
riscos de instabilidade ou quebra do sistema e facilitar a manutenção de instalações
minimalistas, oferecendo ao usuário controle total e transparente sobre todos os
componentes instalados.

Para quem utiliza o `Slackware Current`, o gerenciador auxilia na identificação
imediata de novos pacotes adicionados a categorias específicas do sistema. Isso evita
que pacotes essenciais sejam esquecidos durante a rotina de atualização e previne
problemas causados pela falta de dependências. Já no `Slackware Stable`, a ferramenta
oferece uma visualização clara e organizada de todas as atualizações de segurança e
correções disponíveis. Além disso, usuários que desejam experimentar pacotes da
ramificação `testing` contam com opções que ajuda no gerenciamento desses pacotes com
segurança e praticidade, minimizando riscos à integridade do ambiente.

A interface conta com suporte completo à exibição organizada por categorias, tornando
a navegação intuitiva e eficiente. O sistema de atualizações foi estruturado para
respeitar regras de prioridade e listas de bloqueio configuradas pelo usuário, além
de analisar as atualizações mais recentes de forma isolada por repositório, em vez
de misturar a lista geral de pacotes. Isso impede conflitos entre diferentes fontes
de software e reduz drasticamente a possibilidade de quebrar pacotes de terceiros
instalados na máquina. Caso prefira, o usuário também pode gerenciar e atualizar
cada repositório individualmente.

Para completar a experiência, o **Klass** integra recursos que permitem gerenciar
**SlackBuilds** com extrema facilidade, centralizando a preparação, instalação e
manutenção de softwares adicionais da comunidade usando um fluxo único e
descomplicado.

## 🪶 Filosofia

Como sabemos, a principal filosofia original do **Slackware** é o princípio `KISS`
(**K**eep **I**t **S**imple, **S**tupid) que, na prática, se traduz no clássico
estilo `DIY` (**D**o **I**t **Y**ourself), ou seja, **faça você mesmo**.
Por essa razão, a distribuição tradicionalmente evita utilitários gráficos pesados
e abstrações que escondem o funcionamento interno do sistema, incentivando o
usuário a manter o domínio total sobre arquivos de configuração e linhas de comando.

À primeira vista, a proposta de um gerenciador de pacotes gráfico pode parecer
oposta a essa filosofia. No entanto, o **Klass** foi concebido exatamente para
respeitar os pilares fundamentais do Slackware, atuando apenas como um facilitador
visual e nunca como uma caixa preta que toma decisões ocultas. A ferramenta não
realiza modificações complexas nem aplica mudanças no sistema sem a autorização
explícita do usuário.

A única automação presente no aplicativo é uma verificação discreta para checar se
existem novidades na base de dados dos repositórios configurados. Esse aviso serve
apenas para informar o usuário, deixando totalmente para o usuário a decisão de
sincronizar os repositórios e aplicar as atualizações no sistema quando achar
conveniente.

Além disso, a interface preserva a experiência e a familiaridade de um ambiente de
linha de comando. Durante a atualização da base de dados, o usuário acompanha o processo
com a mesma clareza e saída detalhada de um terminal tradicional. Toda a rotina de
gerenciamento de pacotes, incluindo instalações, remoções e atualizações, segue
rigorosamente essa mesma lógica: oferecer organização e praticidade visual sem abdicar
do controle absoluto e da simplicidade que definem o Slackware.

## ✨ Funcionalidades

- **🪄 Atualização do DataBase**  
  Verificação automática de atualizações da base de dados de todos os repositórios
  configurados. O usuário decide se vai atualizar a base de dados e o sistema. Não
  existe nenhuma opção para automatizar esse processo, pois isso exigiria um *helper*
  privilegiado rodando em segundo plano desde a inicialização do sistema, além da
  dificuldade de depurar posteriormente qualquer possibilidade de quebra por conta
  de uma regra mal definida, por exemplo.

- **🔄 Atualização do Sistema**  
  A atualização do sistema funciona levando em conta as atualizações de pacotes
  por repositório, e não pela versão mais alta disponível entre todos os repositórios 
  configurados. Em relação ao repositório oficial, `testing` **(se configurado)**
  prioriza `patches`, que por sua vez prioriza os pacotes oficiais originais, já que
  no Slackware Stable as atualizações ficam em `patches`. Repositórios de terceiros
  não se misturam: ao instalar ou atualizar os pacotes, as dependências são buscadas
  apenas no mesmo repositório em que o pacote se encontra, garantindo maior
  compatibilidade e estabilidade. Qualquer decisão diferente dessa cabe ao usuário
  definir manualmente e se for preciso, criando as devidas regras.

- **🌍 Configuração da Mirror Oficial**  
  O projeto aproveita a lista conveniente do `slackpkg` em `/etc/slackpkg/mirrors`
  para montar uma relação de repositórios disponíveis e executa um teste de latência
  que exibe os espelhos com o menor tempo de resposta, facilitando a escolha da
  *mirror* mais adequada. Também permite habilitar ou desabilitar facilmente as
  ramificações oficiais `pasture`, `testing` e `extra` (`patches` sempre estará ativo),
  além de oferecer suporte para adicionar uma *mirror* oficial manualmente.

- **📂 Suporte a Repositórios de Terceiros**  
  O programa conta com uma lista prévia de repositórios de terceiros devidamente
  testados, exibindo apenas as opções compatíveis com a versão do seu sistema.
  Para esses repositórios não foram implementados testes de latência. Também é
  possível cadastrar repositórios adicionais manualmente.

- **🏗️ Configuração de SlackBuilds (Oficial e Terceiros)**  
  Suporte integrado para configurar tanto a *mirror* oficial do SlackBuilds.org
  (SBo) quanto repositórios de SlackBuilds de terceiros, facilitando a busca,
  preparação, compilação e manutenção de softwares da comunidade diretamente
  pela interface.

- **🔐 Configurações de Verificações de Segurança**  
  Controle granular sobre a integridade e autenticidade dos pacotes baixados.
  Todas as opções são ativas por padrão, mas o usuário pode desativar ou
  ajustar verificações de *checksum* MD5 dos pacotes, validação de assinatura
  GPG dos pacotes individuais e verificação de assinatura da lista de
  *checksums* dos repositórios.

- **🔝 Gerenciamento de Prioridades e Exceções**  
  Permite adicionar regras de exceções e bloqueios por pacote ou por categoria.
  Também possibilita priorizar pacotes por repositório, recurso ideal para sobrepor
  um pacote de terceiro acima de um pacote oficial do Slackware como o `ffmpeg`,
  por exemplo.

- **👁️ Modos de Visualização**  
  Essa função ordena o catálogo em diferentes filtros de visualização para
  facilitar a navegação e a visualização de operações pendentes:
    - 📌 **Todos os pacotes**;
    - 📌 **Instalados**;
    - 📌 **Não instalados**;
    - 📌 **Atualizações**;
    - 📌 **Pacotes bloqueados**;
    - 📌 **Pacotes priorizados**;
    - 📌 **Pacotes com ações pendentes**.

- **🔍 Pesquisa Avançada**  
  O gerenciador conta com uma barra de pesquisa dinâmica e instantânea que filtra os
  resultados em tempo real conforme você digita. A busca respeita o contexto da aba 
  selecionada na lista de pacotes, permitindo localizar softwares específicos,
  inclusive entre os itens instalados, disponíveis ou com atualizações pendentes,
  por exemplo, além de possibilitar o refinamento da consulta dentro de categorias
  individuais do sistema ou de repositórios específicos.

- **📊 Barra de Status**  
  O programa conta com uma barra de status completa que exibe em tempo real todas as
  informações essenciais sobre o estado dos repositórios, pacotes e operações em
  andamento para agilizar o gerenciamento dos pacotes.

- **🚀 Configuração de Pós-Instalação**  
  O programa oferece rotinas úteis de pós-instalação que podem ser executadas
  automaticamente após a instalação de pacotes ou atualização do sistema. O usuário
  pode acessar as configurações e escolher exatamente quais ações fazem sentido
  para o seu ambiente.

- **🛠️ Gerenciamento de Arquivos de Configuração (.new)**  
  Suporte integrado para localizar, revisar e gerenciar os arquivos de configuração
  `.new` gerados após as atualizações do Slackware. O usuário pode comparar as
  diferenças diretamente pela interface e decidir se deseja manter o arquivo atual
  ou aplicar o novo, criando automaticamente por padrão, um backup `.orig` por
  segurança para o caso de uma possível reversão.

- **📜 Visualizador de Changelogs dos Repositórios**  
  Visualizador integrado para acompanhar os históricos de alterações (*changelogs*)
  de todos os repositórios configurados, facilitando a consulta detalhada do que foi
  adicionado, atualizado, corrigido ou removido antes mesmo de aplicar qualquer
  alteração no sistema.

- **📦 Gerenciamento de Pacotes Disponíveis até o Momento**

    - 📌 **Instalação:** Suporte à instalação com busca de dependências adicionais.
      Utiliza `upgradepkg --install-new` para instalar.

    - 📌 **Atualização:** Suporte à atualização com busca de possíveis novas dependências.
      Utiliza `upgradepkg --install-new` para atualizar.

    - 📌 **Reinstalação:** Suporte à reinstalação de pacotes caso estejam disponíveis em
      cache ou no espelho oficial. Utiliza `upgradepkg --install-new --reinstall`
      para reinstalar.

    - 📌 **Rollback:** Recurso dedicado para restaurar os pacotes originais oficiais do
      sistema caso um pacote de terceiro ou de outra ramificação precise ser revertido
      para o estado padrão da distribuição (não se tratando necessariamente de um
      simples *downgrade* de versão).

    - 📌 **Desinstalação:** Suporte básico de remoção de pacotes sem tentar caçar
      dependências órfãs automaticamente, mantendo a limpeza de pacotes desnecessários
      sob total controle do usuário. Utiliza `removepkg` para remover.

## 🧩 Dependências

O Klass pode ser considerado um front-end para o `pkgtools`. Ele é feito para funcionar
no `Slackware` sem dependências adicionais. Mas para um sistema minimalista, é necessário
garantir alguns requisitos:

- **cmake >= 3.27:** Necessário para compilação do programa.
- **gpgme:** Verificação criptográfica OpenPGP para validar assinaturas `.asc`.
- **libarchive:** Para o instalador validar pacotes Slackware `.txz, .tgz, .tbz, .tlz`.
- **libnotify:** Notificações nativas da área de trabalho.
- **pkgtools:** Gerenciador de pacotes do Slackware.
- **polkit:** Binário `/usr/bin/pkexec`, daemon polkitd e bibliotecas de autorização.
- **slackpkg:** Acesso ao `/etc/slackpkg/mirrors`.
  (Duvido que alguém seja doido de mexer, mas vale o aviso).
- **qt6:** Toolkit para a interface gráfica.
- **zlib:** Descompressão em memória (junto ao mmap) dos arquivos `.gz`.

> #### OBSERVAÇÃO:
>
> - `polkit` depende do `dbus`, `pam` e `shadow` para funcionar.
>
> - Dependendo da interface, é necessário um agente polkit: 
>   - **KDE Plasma:** `polkit-kde-agent-1` e `polkit-qt-1`.
>   - **XFCE:** `polkit-gnome`.

## 📥 Compilação e Instalação

Se você preferir compilar o pacote, vai precisar do kit de desenvolvimento `d`
instalado no Slackware, o que já é o padrão em instalações completas.

### ⚙️ Build Tradicional

Segue o método convencional e totalmente manual.

```sh
$ git clone https://github.com/LinuxProativo/klass.git
$ cd klass

### CMake Padrão

$ mkdir build && cd build
$ cmake -DCMAKE_BUILD_TYPE=Release ..
$ make -j$(($(nproc) + 1)) 
$ sudo make install

### CMake + Ninja

$ mkdir build && cd build
$ cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
$ ninja
$ sudo ninja install

```

### 📦 Com SlackBuild

O melhor mesmo é gerar o pacote.

```sh
$ git clone https://github.com/LinuxProativo/klass.git
$ cd klass/slackware
$ chmox +x ./klass.SlackBuild
$ sudo ./klass.SlackBuild 
```

Essa versão do Slackbuild já faz a instalação e atualização do pacote no sistema.

## ⭐️ Experiência de usuário

A interface, a arquitetura e o comportamento do **Klass** foram projetados com foco
total na experiência do usuário e na redução da curva de aprendizado, tornando a
administração do Slackware fluida mesmo para quem está começando. Entre os principais
destaques estão:

- **🎨 Interface minimalista e intuitiva**  
  O visual do programa foi pensado para ser limpo, direto e simplificado, evitando
  poluição visual e apresentando apenas as informações e ferramentas realmente
  relevantes para cada tarefa.

- **🔔 Integração com o sistema e barra de status**  
  O aplicativo conta com um ícone na área de notificação (*system tray*) e pode ser
  configurado para iniciar automaticamente junto ao sistema. Somado a isso, a barra
  de status mantém visíveis de forma clara todas as operações pendentes e o
  estado atual dos repositórios.

- **🔑 Autenticação inteligente e segura**  
  Na maioria das vezes, você precisará digitar a senha de superusuário apenas uma
  única vez durante a sessão. Ao autenticar, o programa inicia um *helper* privilegiado
  temporário que elimina a necessidade de redigitar senhas a cada ação, revogando
  esses privilégios imediatamente assim que o aplicativo é encerrado ou minimizado
  para a área de notificação.

- **📋 Inspeção prática e cópia rápida**  
  Todos os detalhes técnicos e listagens exibidos nas abas de `Informações` e `Arquivos`
  de cada pacote são facilmente selecionáveis e copiáveis, agilizando diagnósticos,
  buscas por caminhos de instalação ou consultas rápidas.

- **📦 Suporte completo a SlackBuilds**  
  Os pacotes e scripts do SlackBuilds contam com gerenciamento simplificado e integrado
  diretamente na interface, permitindo pesquisar, preparar e instalar softwares da
  comunidade sem complicações.

- **💿 Instalador embutido para pacotes locais**  
  Pacotes `.txz` ou `.tgz` baixados manualmente da internet podem ser abertos e instalados
  com facilidade através do instalador de pacotes nativo integrado ao próprio **Klass**.

- **🚧 EM BREVE — Conversão de pacotes externos**  
  Pacotes nos formatos `.deb` e `.rpm` poderão ser convertidos e instalados no sistema de
  maneira simples e assistida.

- **🚧 EM BREVE — Gerenciamento de AppImages**  
  Suporte dedicado para integrar, organizar e gerenciar aplicativos no formato `AppImage`
  ao menu do sistema com facilidade.

## ⚙️ Comportamento e Configurações

Para manter a organização e seguir os padrões do sistema Linux, o gerenciador de pacotes
**Klass** utiliza o diretório `/var/lib/klass` como área principal de armazenamento
para as bases de dados sincronizadas e para o cache local de pacotes e scripts:

- **`/var/lib/klass/database`**  
  Diretório onde são armazenadas as bases de dados e listas de pacotes sincronizadas
  de todos os repositórios binários configurados, mantendo cada repositório isolado
  no seu próprio subdiretório.

- **`/var/lib/klass/packages`**  
  Local destinado ao cache de download dos pacotes binários (`.txz` e `.tgz`) baixados
  para instalação, atualização ou reinstalação, também devidamente separados por
  repositório de origem.

- **`/var/lib/klass/database_slackbuilds`**  
  Armazena os índices, metadados e árvores de diretórios sincronizadas dos
  repositórios do SlackBuilds.org (SBo) e de repositórios de SlackBuilds de terceiros.

- **`/var/lib/klass/slackbuilds`**  
  Área de trabalho e cache onde os arquivos fonte, scripts `.SlackBuild` e pacotes
  compilados localmente são baixados, preparados e construídos antes da
  instalação no sistema.

- **`/etc/klass/klass.conf`**  
  Arquivo principal de configurações globais do gerenciador de pacotes. Concentra
  as regras de repositórios, prioridades, bloqueios e verificações de segurança que
  afetam o sistema como um todo, preparando o terreno para um futuro suporte nativo
  em modo linha de comando (CLI).

- **`$HOME/.config/Klass/Klass.conf`**  
  Arquivo de configurações individuais do usuário. Guarda preferências visuais da
  interface, estado das janelas, opções de inicialização na bandeja do sistema
  e demais ajustes pessoais que não exigem privilégios administrativos
  para serem manipulados.

## 📟 Economia de memória

Trabalhando para mais melhorias. Relatório assim que possível.  
Changelog já dá uma ideia.

Esse comando já ajuda a visualizar:
```
for p in $(pgrep klass); do cat /proc/$p/status | grep -i VmRSS; done
```

## 🛠️ Opções de Tarefas de Pós-Instalação Disponíveis

As ferramentas oficiais do Slackware tradicionalmente não automatizam diversas operações
de configuração posterior, deixando a cargo do administrador executar comandos manuais
conforme a necessidade. No entanto, com a evolução da distribuição no **Slackware 16**
(e no *Current*), o próprio sistema já realiza algumas dessas tarefas nativamente:

- **⚙️ Geração de imagem inicial (`mkinitrd`)**  
  Executada automaticamente pelo script de instalação (`doinst.sh`) dos pacotes oficiais
  de kernel, pois o Slackware 16 não conta mais com o `kernel-huge`.

- **📋 Atualização do GRUB (`update-grub`)**  
  Acionada automaticamente pelo `doinst.sh` após a instalação ou atualização dos pacotes
  oficiais de kernel.

- **🔄 Bibliotecas compartilhadas (`ldconfig`)**  
  Executada nativamente pelos utilitários do `pkgtools` durante as rotinas de
  gerenciamento de pacotes.

Para complementar esse comportamento nativo e cobrir cenários personalizados, pacotes de
terceiros ou outros carregadores de inicialização, o **Klass** permite executar rotinas
administrativas adicionais de forma automatizada após a conclusão das transações de
pacotes. Essas tarefas garantem a integridade dos menus gráficos, caches de ícones e
fontes, índices de manuais, módulos externos e bootloaders como `LILO` ou `ELILO`.

Todas essas opções ficam centralizadas na aba **Ações Administrativas** nas configurações
do aplicativo, dando total liberdade para que o usuário escolha exatamente quais tarefas
fazem sentido ativar no seu ambiente.

1. **Atualizar índice de páginas de manual (`mandb`)**
    - **Comando:** `/usr/bin/mandb -q`  
      Reconstrói o índice do banco de dados das páginas de manual (`man`),
      permitindo pesquisas rápidas via terminal.

2. **Atualizar banco de dados MIME (`update-mime-database`)**
    - **Comando:** `/usr/bin/update-mime-database /usr/share/mime`  
      Registra e padroniza as associações de tipos de arquivo (MIME types)
      do sistema para que os gerenciadores de arquivos e aplicações
      identifiquem novos formatos.

3. **Atualizar banco de dados de arquivos Desktop (`update-desktop-database`)**
    - **Comando:** `/usr/bin/update-desktop-database -q`  
      Atualiza o cache dos lançadores `.desktop`, garantindo que os novos aplicativos
      instalados apareçam instantaneamente no menu do ambiente gráfico.

4. **Atualizar cache de temas de ícones GTK (`gtk-update-icon-cache`)**
    - **Comando:** `/usr/bin/gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor`  
      Regenera o arquivo `icon-theme.cache` do tema base, otimizando o consumo de
      memória e acelerando o carregamento visual dos ícones nas aplicações.

5. **Atualizar carregador de boot LILO (`lilo`) com suporte multi-kernel**
    - **Comando:** `/sbin/lilo` (com varredura dinâmica e teste preventivo)  
      Varre `/boot/vmlinuz-*` e `/boot/initrd-*.gz`, gerando novas entradas no
      `/etc/lilo.conf` para versões de kernel ainda não cadastradas
      (com labels de até 15 caracteres). Executa um teste preventivo em memória
      (`/sbin/lilo -t`) e, somente após confirmação de integridade, grava o
      novo mapa na MBR do disco.

6. **Atualizar carregador de boot ELILO (Sincronização UEFI multikernel)**
    - **Comando:** Sincronização automatizada para `/boot/efi/EFI/Slackware/`  
      Projeta o suporte nativo a múltiplos kernels em sistemas UEFI com ELILO:
      - Copia kernels (`vmlinuz-*`) e initrds (`initrd-*.gz`) para o diretório EFI
        desreferenciando links (`cp -L`), contornando a limitação de links em
        partições FAT32.
      - Analisa e atualiza o `/boot/efi/EFI/Slackware/elilo.conf`, criando seções
        de boot individuais para cada versão de kernel mapeada.

7. **Recompilar módulos do VirtualBox (`vboxconfig` / `rcvboxdrv`)**
    - **Comando:** `/sbin/vboxconfig` (com fallback para `/sbin/rcvboxdrv setup` ou `/etc/rc.d/rc.vboxdrv setup`)  
      Recompila e recarrega os módulos de driver do VirtualBox
      (`vboxdrv`, `vboxnetflt`, `vboxnetadp`) contra os cabeçalhos (`kernel-headers`)
      do novo kernel instalado.

## 🛡️ Segurança do Helper

Geralmente, o **Helper** é um serviço executado com privilégios de **root** responsável
por realizar operações privilegiadas que podem ser solicitadas por algum programa sendo
executado como usuário comum.

Como a comunicação no **Klass** ocorre usando um **QLocalServer** configurado com
acesso global (`WorldAccessOption`), foram implementadas diversas camadas de validação
para garantir que o Helper seja utilizado apenas pelo próprio programa. Dentre eles:

- **Autenticação do Cliente Utilizando `SO_PEERCRED`**  
  Ao receber uma nova conexão, o Helper obtém as credenciais reais do processo remoto
  utilizando `SO_PEERCRED`, fornecido pelo kernel Linux. Com essas informações,
  é possivel verificar:
    * PID do processo cliente;
    * UID (usuário);
    * GID (grupo).

  Esses dados são obtidos diretamente pelo kernel e não podem ser forjados por um
  cliente modificado através do protocolo de comunicação. Assim, já previne que certos
  indivíduos usem um cliente modificado para executar operações no helper conforme
  veremos a seguir.

- **Validação do Executável Através de `/proc/<pid>/exe`**  
  Além da identidade do processo, validamos quem iniciou a conexão com o Helper.
  Para isso, é obtido o caminho real do programa através de `/proc/<pid>/exe`.
  O caminho é resolvido utilizando `canonicalFilePath()` e comparado com o caminho do
  próprio binário do Helper. Caso o processo conectado não corresponda exatamente ao
  executável esperado, a conexão é imediatamente rejeitada. Quero ver passar por essa. 

- **Rejeição de Clientes Privilegiados**  
  O Helper também verifica o UID do processo conectado. Conexões de processos executados
  como **root** são rejeitadas, permitindo apenas clientes executados como usuário comum.
  Estou assumindo que ninguém vai usar Slackware como `root` em condições normais.
  > **OBS:** Se isso for um inconveniênte para alguém, talvez eu crio uma config para isso.

- **Confirmação dos privilégios do Helper**  
  Antes de aceitar qualquer operação privilegiada, o Helper verifica se realmente está
  sendo executado como root (`geteuid() == 0`). Caso contrário, nenhuma requisição é
  permitida. Isso é mais uma prevenção contra possíveis falhas.

- **Protocolo Fechado**  
  É o que resolve para segurança real. O protocolo de comunicação aceita apenas um
  conjunto fixo de comandos previamente implementados, como instalação,
  remoção de pacotes, atualização da base de dados e gerenciamento de repositórios.
  Mensagens desconhecidas são descartadas e registradas em log. Não existe interpretação
  dinâmica de comandos enviados pelo cliente.

- **Não Executa Comandos Arbitrários**  
  O Helper **não executa linhas de comando recebidas do cliente**. A interface apenas
  solicita operações previamente definidas, e o Helper decide internamente qual rotina
  será executada. Esse modelo impede que um processo cliente malicioso utilize o Helper
  para executar comandos arbitrários com privilégios de root, reduzindo
  significativamente a superfície para escalonamento de privilégios, que poderia ser
  explorado de alguma forma.

- **Cliente Inteiramente Único**  
  O Helper aceita apenas **uma conexão ativa por vez**. Qualquer tentativa de
  estabelecer uma segunda conexão simultânea é imediatamente rejeitada. Isso simplifica
  o controle de estado interno e evita concorrência entre clientes. E por fim,
  como o klass se conecta imediatamente ao abrir o Helper, nunca que um processo cliente
  modificado teria tempo de ser executado e de pular na frente do programa para se
  conectar ao Helper, a menos que esteja em segundo plano esperando a oportunidade de
  tentar `(o chamado Race Condition)` e ser rejeitado pelas demais proteções. 

- **Isolamento via Namespace Abstrato (Abstract Namespace)**  
  Para eliminar riscos associados a arquivos residuais no sistema de arquivos, o
  servidor de comunicação local (`QLocalServer`) foi configurado utilizando a
  opção `AbstractNamespaceOption` junto ao `WorldAccessOption`. Isso traz duas
  grandes vantagens de segurança e resiliência:

    * **Inexistência de Arquivo Físico**  
      Com o `AbstractNamespaceOption`, o socket não cria um arquivo especial em
      diretórios públicos (como `/tmp`). Com isso, elimina-se completamente qualquer
      vetor de ataque baseado em manipulação de links simbólicos (Symlink Attacks),
      Race Conditions no sistema de arquivos ou sequestro de caminhos de arquivos.

    * **Limpeza Garantida pelo Kernel**  
      O socket fica vinculado diretamente ao ecossistema de rede do kernel Linux.
      Se o Helper ou o sistema sofrerem uma queda inesperada, o socket é destruído
      instantaneamente pelo sistema. Isso evita o problema de sockets
      **"órfãos"** no sistema, que poderiam bloquear reinicializações ou ser
      inspecionados por invasores.

- **Validação das Requisições**  
  Antes de executar as operações, o Helper realiza validações básicas dos parâmetros
  recebidos, ignorando requisições malformadas ou incompletas.

- **Encerramento Automático por Inatividade**  
  Um temporizador de inatividade encerra automaticamente o Helper quando ele deixa de
  ser utilizado, reduzindo o tempo de exposição do processo privilegiado em execução.

## 🚀 Futuras Funcionalidades

Segue as implementações para o futuro:
  - Conversão e instalação de pacotes RPM.
  - Conversão e instalação de pacotes DEB.
  - Suporte a Integração de Binários AppImage.
  - Suporte a configuração de plugins adicionais:
    - cpak.
    - dbin.
    - soar.
  - Sistema de catálogo de dependências baseado nas dependencias de pacotes do
    repositório de SlackBuilds, para prever dependencias necessárias.
  - Verificação de dependencias estimadas via ldd e binários.
  - Plugin de configuração e instalação de drivers nvidia.
  - Suporte a checksum mais seguros se disponíveis.
  - Remoção de pacotes obsoletos oficiais para o current. 

A remoção de pacotes obsoletos vai ignorar por padrão pacotes de terceiros e só
vai agir em pacotes sem tag e tags tipo _slack*. Para quem criar os próprios pacotes,
adicionar as suas próprias tags ajudam a evitar remoções acidentais.

> **INTEGRAÇÃO FLATPAK:**  
> Só SSSSEEEEE eu tiver muita vontade, SSSSEEEEE eu achar que vai ser útil e vai valer
> a pena e SSSSEEEEE alguém insistir MMMMMUUUUUITO, aí talvez eu invente um plugin
> adicional.
>
> **INTEGRAÇÃO NIX:**  
> Sei que tem gente que usa no Slackware e não vive sem, mesmos termos acima.
>
> **INTEGRAÇÃO SNAP:**  
> Eu já vi gente (pelo menos um) querendo isso no Slackware. Não vai Rolar.

## Contrubuição

Liberado contribuições relacionado a bugs e instabilidades e podem ser reportados em Issues.

## 📬 Contato & Suporte

* 📧 **Email:** [m10ferrari1200@gmail.com](mailto:m10ferrari1200@gmail.com)
* 📧 **Email:** [contatolinuxdicaspro@gmail.com](mailto:contatolinuxdicaspro@gmail.com)
