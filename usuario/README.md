# usuario

Programas em C que usam a urna pelo `/dev/urna`. O módulo precisa estar carregado.

## Como compilar

```
make
```

Gera `urna_cli` e `urna_stress`. Usa só a biblioteca padrão do C e o `../include/urna_ioctl.h`.
`make clean` apaga os executáveis.

## Permissão

O `/dev/urna` é criado só para o root, então rode com `sudo` ou libere antes:

```
sudo chmod 666 /dev/urna
```

## urna_cli

Faz uma operação por vez: abre o `/dev/urna`, chama `write`, `read` ou `ioctl` e fecha.

```
./urna_cli votar ELEITOR CANDIDATO   # write "ELEITOR CANDIDATO" (candidato 0 = branco)
./urna_cli apurar                    # read: mostra a apuração
./urna_cli abrir                     # ioctl URNA_ABRIR
./urna_cli encerrar                  # ioctl URNA_ENCERRAR
./urna_cli zerar                     # ioctl URNA_ZERAR
./urna_cli candidatos N              # ioctl URNA_SET_CANDIDATOS
./urna_cli periodo SEGUNDOS          # ioctl URNA_SET_PERIODO (0 = sem limite)
./urna_cli stats                     # ioctl URNA_GET_STATS
./urna_cli ioctl_invalido            # manda um ioctl que não existe (usado nos testes)
```

Quando dá certo, `votar` imprime `voto registrado`, `apurar` e `stats` imprimem os dados
e os outros comandos imprimem `<comando>: ok`. Quando o módulo recusa,
o `perror` mostra o motivo e o programa sai com código 1. Exemplo:

```
$ ./urna_cli votar 1 1
votar: Operation not permitted        # a urna ainda não foi aberta
$ ./urna_cli abrir
abrir: ok
$ ./urna_cli votar 1 1
voto registrado
$ ./urna_cli votar 1 2
votar: File exists                    # o eleitor 1 já votou
```

## urna_stress

Teste de concorrência. Uso:

```
./urna_stress [PROCESSOS VOTOS]       # padrão: 4 processos, 25000 votos cada
```

O que ele faz:

1. Encerra a urna (se estava aberta), zera e abre de novo.
2. Guarda as estatísticas de antes (`URNA_GET_STATS`).
3. Cria os processos com `fork`. O filho `p` vota com os eleitores `p*VOTOS+1` até `p*VOTOS+VOTOS`,
   então nenhum eleitor se repete entre os filhos e todos os votos deveriam ser aceitos.
4. Espera todos os filhos com `wait` e encerra a urna.
5. Confere por dois caminhos: o `TOTAL` da apuração (`read`) e o aumento de `votos_validos`
   (`ioctl`). Os dois têm que ser iguais a `PROCESSOS x VOTOS`.

Saída esperada:

```
4 processos x 25000 votos = 100000 votos
TOTAL na apuracao: 100000
votos_validos novos: 100000
OK
```

Se algum voto se perdesse por falta de sincronização no módulo, o total ficaria menor e o programa imprimiria `FALHOU`.
