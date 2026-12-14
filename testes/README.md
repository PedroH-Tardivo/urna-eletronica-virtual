# testes

Script `testar.sh` que testa o módulo e os programas de usuário automaticamente.

## Como rodar

Compilar antes o módulo e os programas, depois rodar como root:

```
cd ../modulo && make
cd ../usuario && make
cd ../testes
sudo ./testar.sh
```

O script tira o módulo se ele estiver carregado, limpa o `dmesg` e carrega e descarrega o
módulo sozinho. Cada teste imprime `OK` ou `FALHOU` e no fim aparece o resumo:

```
passaram: 24   falharam: 0
```

O código de saída do script é 0 só se todos passaram.

## O que cada teste confere

| Nº | Teste | Como confere |
|---|---|---|
| 1 | carregar cria /dev/urna e /proc/urna | `insmod` e os dois arquivos existem |
| 2 | parâmetro inválido não carrega | `insmod candidatos=50` dá `Invalid parameters` e não cria o /dev/urna |
| 3 | votar com a urna fechada | `Operation not permitted` |
| 4 | abrir | `/proc/urna` mostra `estado: ABERTA` |
| 5 | abrir duas vezes | `Device or resource busy` |
| 6 | voto válido | `voto registrado` |
| 7 | voto duplo | o mesmo eleitor de novo dá `File exists` |
| 8 | candidato inexistente | candidato 9 dá `Numerical argument out of domain` |
| 9 | eleitor fora do intervalo | eleitor 0 dá `Numerical result out of range` |
| 10 | formato errado | `abc` dá `Invalid argument` |
| 11 | candidatos com a urna aberta | `candidatos=5` no /proc dá `Device or resource busy` |
| 12 | /proc não mostra parcial | sem a linha `votos:` com a urna aberta |
| 13 | read com a urna aberta não mostra parcial | `ESTADO: ABERTA` e nenhum `CANDIDATO` |
| 15 | ioctl desconhecido | `Inappropriate ioctl for device` |
| 16 | concorrência | `urna_stress 4 25000` dá `OK` 5 vezes seguidas |
| 17 | estatísticas coerentes | `abertos_agora: 1`, `votos_validos` maior que 0 e a linha `duracao_ms` com um número |
| 18 | zerar limpa o bitmap | depois de zerar, o eleitor 1 vota de novo |
| 21 | período com a urna fechada | `periodo 2` dá `ok` |
| 22 | voto dentro do prazo | `voto registrado` |
| 23 | voto depois do prazo | depois de `sleep 3`, `Operation not permitted` |
| 24 | urna encerrou sozinha | `/proc/urna` mostra `estado: ENCERRADA` |
| 19 | rmmod remove os arquivos | /dev/urna e /proc/urna somem |
| 20 | carregar e descarregar 10 vezes | nenhum `insmod`/`rmmod` falha |
| 25 | dmesg limpo | sem `BUG`, `Oops` ou `WARNING` no log |

Os testes 19 e 20 rodam depois dos de período porque descarregam o módulo.
Não existe teste 14.

## Observação

O script usa `LC_ALL=C` para as mensagens de erro saírem em inglês, assim o `grep` funciona
em qualquer VM, mesmo com o sistema em português.
