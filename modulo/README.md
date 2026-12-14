# modulo

Código do módulo do kernel `urna.ko`.

## Arquivos

| Arquivo | O que tem |
|---|---|
| `urna_internal.h` | `struct urna` (estado, votos, bitmap de eleitores, mutex, estatísticas), estados e protótipos |
| `urna_main.c` | `urna_init` e `urna_exit`, parâmetros do módulo, `open`, `release`, `read` (apuração) e `write` (voto) |
| `urna_ctl.c` | os 6 comandos `ioctl`, mudança de candidatos e de período, `urna_verifica_prazo` |
| `urna_proc.c` | criação e remoção do `/proc/urna`, leitura (estado e estatísticas) e escrita (configuração) |
| `Makefile` | junta os três `.c` em um módulo só (`urna-objs`) |

O cabeçalho `../include/urna_ioctl.h` também é usado aqui (o Makefile coloca a pasta no `-I`).

## Como compilar

Precisa dos headers do kernel que está rodando (`/lib/modules/$(uname -r)/build`):

```
make
```

Gera `urna.ko`. `make clean` apaga os arquivos gerados.

## Como carregar e descarregar

```
sudo insmod urna.ko                       # valores padrão
sudo insmod urna.ko candidatos=4 periodo=60
lsmod | grep urna
modinfo urna.ko                           # mostra os parâmetros
sudo dmesg | tail                         # mensagens do módulo
sudo rmmod urna
```

Parâmetros: `candidatos` (2 a 10, padrão 3), `max_eleitores` (1 a 1000000, padrão 100000)
e `periodo` (0 a 86400 segundos, padrão 0 = sem limite). Depois de carregado, o valor
de cada um aparece em `/sys/module/urna/parameters/`.

## O que o init faz (e o exit desfaz)

O `urna_init` faz os passos abaixo nesta ordem. Se um passo falha, o código pula
(`goto`) para um rótulo que desfaz só os passos anteriores, na ordem inversa.
O `urna_exit` desfaz tudo, também na ordem inversa.

| Passo | Função | Desfeito por |
|---|---|---|
| 1 | valida `candidatos`, `max_eleitores` e `periodo` | (nada para desfazer) |
| 2 | `bitmap_zalloc` - 1 bit por eleitor | `bitmap_free` |
| 3 | `alloc_chrdev_region` - pega um major livre | `unregister_chrdev_region` |
| 4 | `cdev_init` + `cdev_add` - liga o major/minor ao `urna_fops` | `cdev_del` |
| 5 | `class_create` - cria `/sys/class/urna` | `class_destroy` |
| 6 | `device_create` - o udev cria o `/dev/urna` | `device_destroy` |
| 7 | `urna_proc_criar` - cria o `/proc/urna` | `urna_proc_remover` |

## Concorrência

Todos os campos da `struct urna` são protegidos pelo mutex `urna.lock`. Toda função que lê
ou muda a urna pega o lock antes e solta no fim. As cópias entre o usuário e o kernel
(`copy_from_user` e `copy_to_user`) ficam fora do lock, porque podem dormir.

## Período de votação

Não tem timer. A função `urna_verifica_prazo` (em `urna_ctl.c`) é chamada com o lock pego no
começo do `read`, do `write`, do `ioctl` e da leitura/escrita do `/proc/urna`. Se a urna está
ABERTA e já passou `periodo_s` segundos desde a abertura, ela muda o estado para ENCERRADA.

## Mensagens no dmesg

```
urna: carregada, major 236 minor 0, 3 candidatos e 100000 eleitores
urna: votacao aberta
urna: votacao encerrada
urna: periodo de votacao acabou
urna: votos zerados
urna: modulo removido
```
