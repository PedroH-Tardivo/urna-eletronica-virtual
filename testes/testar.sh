#!/bin/bash
# Descrição: Testes da urna eletrônica. Rodar a partir da pasta testes, como root:
#   sudo ./testar.sh
# Antes compilar: make na pasta modulo e na pasta usuario.
#
# Cada teste imprime OK ou FALHOU e no fim mostra quantos passaram.
# O script carrega e descarrega o módulo sozinho (insmod/rmmod).
#
# Autor: Guilherme Fiuza

#Mensagens de erro em inglês, para o grep funcionar em qualquer VM
export LC_ALL=C
cd "$(dirname "$0")" #vai para a pasta do script

#Caminhos do módulo e dos programas, relativos à pasta testes
MOD=../modulo/urna.ko
CLI=../usuario/urna_cli
STRESS=../usuario/urna_stress

#Contadores de testes que passaram e que falharam
ok=0
falhou=0

#Resultado NOME CODIGO  (código 0 = passou)
resultado() {
	if [ "$2" -eq 0 ]; then #$2: segundo argumento
		echo "OK      $1"
		ok=$((ok + 1)) #$(( )): conta com inteiros
	else
		echo "FALHOU  $1"
		falhou=$((falhou + 1))
	fi
}

#Uso: confere NOME TEXTO_ESPERADO COMANDO...
#Roda o comando e vê se a saída (ou o erro) tem o texto esperado
confere() {
	nome=$1
	esperado=$2
	shift 2 #tira nome e esperado; sobra o comando
	saida=$("$@" 2>&1) #"$@": o resto dos argumentos; 2>&1 junta o erro
	echo "$saida" | grep -q -- "$esperado" #-q: só o código de saída
	resultado "$nome" $? #$?: código do último comando
}

#Escreve direto no /dev/urna, como o echo do terminal
votar() {
	echo "$1" > /dev/urna
}

#Confere se pode rodar: precisa de root (insmod) e dos arquivos compilados
if [ "$(id -u)" -ne 0 ]; then #0 = root
	echo "rode com sudo"
	exit 1
fi
if [ ! -f $MOD ] || [ ! -x $CLI ] || [ ! -x $STRESS ]; then #-f: existe; -x: executável
	echo "compile antes: make em modulo/ e em usuario/"
	exit 1
fi

#Começa sempre do mesmo jeito: sem o módulo carregado e com o log limpo
rmmod urna 2>/dev/null #se ficou carregada de antes
dmesg -C #limpa o log para o teste 25

#1 e 2: carregar
insmod $MOD candidatos=3
[ -e /dev/urna ] && [ -e /proc/urna ] #-e: o arquivo existe
resultado "1  carregar cria /dev/urna e /proc/urna" $?

rmmod urna
saida=$(insmod $MOD candidatos=50 2>&1)
echo "$saida" | grep -q "Invalid parameters" && [ ! -e /dev/urna ] #é o -EINVAL do init
resultado "2  parametro invalido nao carrega" $?
insmod $MOD candidatos=3

#3 a 12: votos e validações
confere "3  votar com a urna fechada" "Operation not permitted" $CLI votar 1 1
$CLI abrir > /dev/null
confere "4  abrir" "estado: ABERTA" cat /proc/urna
confere "5  abrir duas vezes" "Device or resource busy" $CLI abrir
confere "6  voto valido" "voto registrado" $CLI votar 1 2
confere "7  voto duplo" "File exists" $CLI votar 1 3
confere "8  candidato inexistente" "Numerical argument out of domain" votar "2 9"
confere "9  eleitor fora do intervalo" "Numerical result out of range" votar "0 1"
confere "10 formato errado" "Invalid argument" votar "abc"
confere "11 candidatos com a urna aberta" "Device or resource busy" \
	bash -c "echo candidatos=5 > /proc/urna" #o > tem que rodar dentro do confere
! grep -q "votos:" /proc/urna #! inverte: passa se NÃO achar
resultado "12 /proc nao mostra parcial" $?

#13: leitura com a votação aberta
saida=$($CLI apurar)
echo "$saida" | grep -q "ESTADO: ABERTA" && ! echo "$saida" | grep -q "CANDIDATO"
resultado "13 read com a urna aberta nao mostra parcial" $?
$CLI encerrar > /dev/null

#15: ioctl que não existe
confere "15 ioctl desconhecido" "Inappropriate ioctl for device" $CLI ioctl_invalido

#16: concorrência, 5 vezes seguidas
erro=0
for i in 1 2 3 4 5; do
	$STRESS 4 25000 | grep -q "^OK" || erro=1 #^: OK no começo da linha
done
resultado "16 concorrencia: 4 processos x 25000 votos, 5 vezes" $erro

#17: estatísticas
saida=$($CLI stats)
echo "$saida" | grep -q "abertos_agora: 1" && echo "$saida" | grep -q "votos_validos: [1-9]" \
	&& echo "$saida" | grep -q "duracao_ms: [0-9]"
resultado "17 estatisticas coerentes" $?

#18: zerar limpa o bitmap
$CLI zerar > /dev/null
$CLI abrir > /dev/null
confere "18 depois de zerar o eleitor 1 vota de novo" "voto registrado" $CLI votar 1 1
$CLI encerrar > /dev/null

#21 a 24: período de votação
$CLI zerar > /dev/null
confere "21 periodo com a urna fechada" "periodo: ok" $CLI periodo 2
$CLI abrir > /dev/null
confere "22 voto dentro do prazo" "voto registrado" $CLI votar 5 1
sleep 3 #passa do período de 2 s
confere "23 voto depois do prazo" "Operation not permitted" $CLI votar 6 1
grep -q "estado: ENCERRADA" /proc/urna
resultado "24 urna encerrou sozinha no prazo" $?

#19 e 20: descarregar
rmmod urna
[ ! -e /dev/urna ] && [ ! -e /proc/urna ]
resultado "19 rmmod remove /dev/urna e /proc/urna" $?

erro=0
for i in $(seq 10); do #seq 10: de 1 a 10
	insmod $MOD || erro=1
	rmmod urna || erro=1
done
resultado "20 carregar e descarregar 10 vezes" $erro

! dmesg | grep -qiE "bug|oops|warning" #-i: maiúscula ou minúscula; -E: | é "ou"
resultado "25 dmesg sem BUG, Oops ou WARNING" $?

#Resumo final
echo
echo "passaram: $ok   falharam: $falhou"
[ $falhou -eq 0 ] #vira o código de saída do script
