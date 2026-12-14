# Urna Eletrônica Virtual

Projeto da disciplina de Sistemas Operacionais (BCC5002) - UTFPR Campo Mourão.

Módulo do kernel Linux que implementa o driver de um dispositivo virtual: uma urna eletrônica.
Os programas votam e consultam o resultado pelo arquivo `/dev/urna`, a urna é controlada
por comandos `ioctl` e o estado e as estatísticas aparecem em `/proc/urna`.

## Como a urna funciona

A urna tem três estados:

```
           URNA_ABRIR                URNA_ENCERRAR
FECHADA  -------------->  ABERTA  ------------------>  ENCERRADA
   ^                                (ou fim do período)     |
   |                       URNA_ZERAR                       |
   +--------------------------------------------------------+
```

- **FECHADA**: ainda não começou. Só aqui dá para mudar o número de candidatos e o período.
- **ABERTA**: recebe votos. O resultado fica escondido (só aparece o total).
- **ENCERRADA**: não recebe mais votos e o resultado é liberado.

O `URNA_ZERAR` também funciona com a urna FECHADA (ela continua FECHADA); só é recusado com a urna ABERTA.

Um voto é o texto `ELEITOR CANDIDATO` escrito no `/dev/urna`. O candidato `0` é o voto em branco.
Cada eleitor só vota uma vez: o módulo guarda um bitmap com 1 bit por eleitor.

Se um período de votação for configurado, a urna encerra sozinha quando o tempo acaba.
Não usamos timer: toda operação na urna confere antes se o prazo já passou.

Todos os acessos aos dados da urna são feitos com um mutex, então vários processos podem
votar ao mesmo tempo sem perder voto (o `urna_stress` testa isso).

## Pastas

```
include/   urna_ioctl.h: comandos ioctl e struct de estatísticas (usado pelo módulo e pelos programas)
modulo/    código do módulo do kernel (urna.ko)
usuario/   programas de usuário: urna_cli e urna_stress
testes/    script testar.sh com os testes automáticos
```

Cada pasta tem um README com mais detalhes.

## O que o enunciado pede e onde está

| Requisito | Onde |
|---|---|
| 1. Módulo carregável em C | `modulo/urna_main.c` (`urna_init` e `urna_exit`) |
| 2. Interface em /proc para configuração e consulta | `modulo/urna_proc.c` (`/proc/urna`) |
| 3. Arquivo de dispositivo em /dev | `modulo/urna_main.c` (`device_create` cria o `/dev/urna`) |
| 4. open, release, read e write | `modulo/urna_main.c` (`urna_open`, `urna_release`, `urna_read`, `urna_write`) |
| 5. Pelo menos três comandos ioctl | `include/urna_ioctl.h` e `modulo/urna_ctl.c` (6 comandos) |
| 6. Programa em C que usa o /dev | `usuario/urna_cli.c` e `usuario/urna_stress.c` |
| 7. Acesso concorrente | mutex `urna.lock` em todas as operações; testado com `urna_stress` |
| 8. Tratamento de erros e validação | validações do `urna_write`, do ioctl, do /proc e dos parâmetros do módulo |
| 9. Estatísticas de uso | `struct urna_stats`, mostrada no `/proc/urna` e pelo `URNA_GET_STATS` |
| 10. Liberar os recursos na saída | `urna_exit` desfaz tudo na ordem inversa do `urna_init` |

## Requisitos para compilar

- Linux com kernel **6.4 ou mais novo** (o `class_create` mudou de assinatura no 6.4).
- `gcc`, `make` e os headers do kernel que está rodando.

Testamos numa VM Debian 13 com o kernel 7.2.3. No Debian/Ubuntu:

```
sudo apt install build-essential linux-headers-$(uname -r)
```

Bibliotecas: o módulo usa só os headers do kernel (`linux/...`). Os programas de usuário usam
só a biblioteca padrão do C e chamadas de sistema (`open`, `read`, `write`, `ioctl`, `fork`, `wait`).
Nenhuma biblioteca externa.

## Como compilar

```
cd modulo
make
cd ../usuario
make
```

O `make` do módulo gera `modulo/urna.ko`. O `make` da pasta usuario gera `urna_cli` e `urna_stress`.
Para apagar os arquivos gerados: `make clean` em cada pasta.

## Como executar

Carregar o módulo (cria o `/dev/urna` e o `/proc/urna`):

```
sudo insmod modulo/urna.ko
sudo dmesg | tail
```

Parâmetros opcionais do módulo:

| Parâmetro | Padrão | Valores aceitos | Significado |
|---|---|---|---|
| `candidatos` | 3 | 2 a 10 | número de candidatos |
| `max_eleitores` | 100000 | 1 a 1000000 | eleitores são numerados de 1 até esse valor |
| `periodo` | 0 | 0 a 86400 | duração da votação em segundos (0 = sem limite) |

Exemplo: `sudo insmod modulo/urna.ko candidatos=4 periodo=60`.
Com um valor inválido o `insmod` falha com `Invalid parameters` e a mensagem aparece no `dmesg`.

O `/dev/urna` é criado só com permissão para o root (`crw-------`), por isso os comandos abaixo
usam `sudo`. Para usar sem `sudo` enquanto o módulo estiver carregado:

```
sudo chmod 666 /dev/urna
```

Descarregar o módulo (remove o `/dev/urna` e o `/proc/urna`):

```
sudo rmmod urna
```

## Exemplo de uso

```
$ sudo ./usuario/urna_cli abrir
abrir: ok
$ echo "42 3" | sudo tee /dev/urna          # eleitor 42 vota no candidato 3
42 3
$ sudo ./usuario/urna_cli votar 8 0         # eleitor 8 vota em branco
voto registrado
$ sudo ./usuario/urna_cli votar 9 2
voto registrado
$ sudo ./usuario/urna_cli votar 42 1        # o eleitor 42 já votou
votar: File exists
$ sudo ./usuario/urna_cli apurar            # com a urna aberta não mostra o resultado
ESTADO: ABERTA
TOTAL: 3
(resultado so depois de encerrar)
$ sudo ./usuario/urna_cli encerrar
encerrar: ok
$ sudo cat /dev/urna
ESTADO: ENCERRADA
TOTAL: 3
BRANCOS: 1 (33.3%)
CANDIDATO 1: 0 (0.0%)
CANDIDATO 2: 1 (33.3%)
CANDIDATO 3: 1 (33.3%)
```

Para começar outra votação: `urna_cli zerar` (volta para FECHADA e apaga os votos) e depois `urna_cli abrir`.

## Interface do /dev/urna

**write** - registra um voto. Texto `ELEITOR CANDIDATO`. Erros:

| Situação | Erro | Mensagem do perror |
|---|---|---|
| texto fora do formato | `EINVAL` | Invalid argument |
| urna não está ABERTA (inclusive depois do prazo) | `EPERM` | Operation not permitted |
| eleitor fora de 1..max_eleitores | `ERANGE` | Numerical result out of range |
| candidato fora de 0..candidatos | `EDOM` | Numerical argument out of domain |
| eleitor já votou | `EEXIST` | File exists |

Cada recusa soma no contador do seu motivo nas estatísticas.

**read** - devolve a apuração em texto. Com a urna ABERTA mostra só o estado e o total.
Com a urna FECHADA ou ENCERRADA mostra os votos e a porcentagem de cada candidato
(calculada com inteiros, porque no kernel não se usa float).

**ioctl** - comandos definidos em `include/urna_ioctl.h`:

| Comando | Argumento | O que faz | Erros |
|---|---|---|---|
| `URNA_ABRIR` | nenhum | FECHADA -> ABERTA | `EBUSY` se não está FECHADA |
| `URNA_ENCERRAR` | nenhum | ABERTA -> ENCERRADA | `EINVAL` se não está ABERTA |
| `URNA_ZERAR` | nenhum | apaga votos e eleitores, volta para FECHADA | `EBUSY` se está ABERTA |
| `URNA_SET_CANDIDATOS` | `int` | muda o número de candidatos (2 a 10) | `EBUSY`, `EINVAL` |
| `URNA_GET_STATS` | `struct urna_stats` | copia as estatísticas para o programa | `EFAULT` |
| `URNA_SET_PERIODO` | `int` | período em segundos (0 a 86400, 0 = sem limite) | `EBUSY`, `EINVAL` |

Comando que não existe devolve `ENOTTY` (Inappropriate ioctl for device).

## Interface do /proc/urna

Leitura (qualquer usuário): `cat /proc/urna`

```
estado: FECHADA
candidatos: 3
max_eleitores: 100000
votos_validos: 0
recusados: formato=0 fechada=0 eleitor=0 candidato=0 duplicado=0
aberturas: 0 abertos_agora: 0
leituras: 0 escritas: 0 ioctls: 0
duracao_ms: 0
periodo_s: 0 tempo_restante_s: 0
votos: branco=0 c1=0 c2=0 c3=0
```

A linha `votos:` não aparece enquanto a urna está ABERTA.

Escrita (só root), um comando por vez:

```
echo candidatos=5 | sudo tee /proc/urna    # só com a urna FECHADA
echo periodo=60 | sudo tee /proc/urna      # só com a urna FECHADA
echo zerar_stats | sudo tee /proc/urna     # zera os contadores de uso
```

## Testes

```
sudo ./testes/testar.sh
```

O script carrega o módulo, testa estados, votos, validações, concorrência, estatísticas, período
e descarregamento, e no fim mostra quantos testes passaram. Detalhes em `testes/README.md`.

## Equipe

- Pedro Tardivo - núcleo do driver (`urna_main.c`, `urna_internal.h`)
- Leonardo Hideki Gen Sato - ioctl, /proc, estatísticas e período (`urna_ioctl.h`, `urna_ctl.c`, `urna_proc.c`)
- Guilherme Fiuza - programas de usuário e testes (`urna_cli.c`, `urna_stress.c`, `testar.sh`)
