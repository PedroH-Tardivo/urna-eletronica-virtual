/*
Descrição: Núcleo do driver da urna eletrônica. Carrega e descarrega o módulo,
cria o /dev/urna e trata open, release, read e write.
    write: registra um voto no formato "ELEITOR CANDIDATO" (ex: echo "42 3" > /dev/urna)
    read:  devolve a apuração em texto (ex: cat /dev/urna)
Os comandos ioctl ficam no urna_ctl.c e o /proc/urna no urna_proc.c.

Autor: Pedro Tardivo
*/

#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/bitmap.h>
#include <linux/uaccess.h> //copy_from_user
#include "urna_internal.h"

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Driver de uma urna eletronica virtual");

//A única urna do módulo. Os outros arquivos acessam pelo extern do urna_internal.h
struct urna urna;

//Parâmetros do módulo: sudo insmod urna.ko candidatos=4
static int candidatos = 3;
module_param(candidatos, int, 0444); //0444: só leitura em /sys/module/urna/parameters
MODULE_PARM_DESC(candidatos, "numero de candidatos (2 a 10)");

static int max_eleitores = 100000;
module_param(max_eleitores, int, 0444);
MODULE_PARM_DESC(max_eleitores, "numero de eleitores (1 a 1000000)");

static int periodo;
module_param(periodo, int, 0444);
	MODULE_PARM_DESC(periodo, "duracao da votacao em segundos (0 = sem limite)");

/*
Chamada a cada open("/dev/urna"). Só conta a abertura nas estatísticas.
Entrada: inode - inode do /dev/urna (não usado)
         f - arquivo aberto pelo processo (não usado)
Saída: 0 se deu certo, -ERESTARTSYS se um sinal interrompeu a espera pelo mutex
*/
static int urna_open(struct inode *inode, struct file *f)
{
	if (mutex_lock_interruptible(&urna.lock)) //se chegar um sinal (Ctrl+C) na espera, desiste
		return -ERESTARTSYS; //o kernel refaz a chamada ou devolve EINTR
	urna.stats.aberturas++;
	urna.stats.abertos_agora++; //o release desconta
	mutex_unlock(&urna.lock);
	return 0;
}

/*
Chamada quando o último close do arquivo acontece. Desconta o open nas estatísticas.
Entrada: inode - inode do /dev/urna (não usado)
         f - arquivo que está sendo fechado (não usado)
Saída: sempre 0
*/
static int urna_release(struct inode *inode, struct file *f)
{
	mutex_lock(&urna.lock); //sem _interruptible: o release não pode falhar
	urna.stats.abertos_agora--;
	mutex_unlock(&urna.lock);
	return 0;
}

/*
Apuração: devolve o resultado em texto, ex: cat /dev/urna
Com a urna ABERTA mostra só o estado e o total, sem o voto de cada candidato.
Com a urna FECHADA ou ENCERRADA mostra os votos e a porcentagem de cada candidato.
Entrada: f - arquivo aberto (não usado)
         buf - buffer do processo onde o texto vai ser copiado
         n - quantos bytes o processo pediu
         pos - posição atual no texto (o kernel guarda entre um read e outro)
Saída: quantos bytes foram copiados, 0 quando o texto acabou,
       -ERESTARTSYS se um sinal interrompeu a espera ou -EFAULT se buf é inválido
*/
static ssize_t urna_read(struct file *f, char __user *buf, //__user: endereço do processo
			 size_t n, loff_t *pos)
{
	char texto[512]; //o scnprintf nunca passa desse tamanho
	int tam = 0; //bytes já escritos em texto
	unsigned long total = 0;
	unsigned long permil;
	int i;

	if (mutex_lock_interruptible(&urna.lock))
		return -ERESTARTSYS;
	urna_verifica_prazo(); //se o período acabou, encerra antes de montar o texto
	if (*pos == 0) //um cat conta uma vez, não por pedaço
		urna.stats.leituras++;

	//Total de votos, somando brancos e candidatos
	for (i = 0; i <= urna.num_candidatos; i++) //<=: soma os brancos (0) também
		total += urna.votos[i];

	tam += scnprintf(texto + tam, sizeof(texto) - tam, "ESTADO: %s\nTOTAL: %lu\n",
			 urna_nome_estado(urna.estado), total);

	if (urna.estado == URNA_ABERTA) {
		//Resultado parcial é sigiloso, como numa urna de verdade
		tam += scnprintf(texto + tam, sizeof(texto) - tam, //devolve o que escreveu
				 "(resultado so depois de encerrar)\n");
	} else {
		//Porcentagem com inteiros: permil = votos * 1000 / total
		for (i = 0; i <= urna.num_candidatos; i++) {
			permil = total ? urna.votos[i] * 1000 / total : 0; //sem float no kernel
			if (i == 0)
				tam += scnprintf(texto + tam, sizeof(texto) - tam,
						 "BRANCOS: %lu (%lu.%lu%%)\n", //%% vira %
						 urna.votos[i], permil / 10, permil % 10);
			else
				tam += scnprintf(texto + tam, sizeof(texto) - tam,
						 "CANDIDATO %d: %lu (%lu.%lu%%)\n",
						 i, urna.votos[i], permil / 10, permil % 10);
		}
	}
	mutex_unlock(&urna.lock);

	//Copia a partir de *pos e avança *pos; quando acabar devolve 0
	return simple_read_from_buffer(buf, n, pos, texto, tam); //faz o copy_to_user
}

/*
Voto: o usuário escreve "ELEITOR CANDIDATO", ex: echo "42 3" > /dev/urna
O candidato 0 é o voto em branco. As validações são feitas nesta ordem e cada recusa
soma um no contador do seu motivo (recusa_formato, recusa_fechada, ...).
Entrada: f - arquivo aberto (não usado)
         buf - texto escrito pelo processo
         n - tamanho do texto
         pos - posição no arquivo (não usada)
Saída: n se o voto foi registrado, ou o erro:
       -EINVAL formato errado, -EPERM urna não está aberta,
       -ERANGE eleitor fora do intervalo, -EDOM candidato inexistente,
       -EEXIST eleitor já votou, -EFAULT buf inválido, -ERESTARTSYS sinal na espera
*/
static ssize_t urna_write(struct file *f, const char __user *buf,
			  size_t n, loff_t *pos)
{
	char texto[32];
	int eleitor, candidato;
	char sobra; //pega o lixo depois dos números
	int lidos = 0; //n inválido: fica 0 e dá -EINVAL
	ssize_t ret;

	//Copia o texto do processo para o kernel e separa os dois números.
	//Fica fora do lock porque o copy_from_user pode dormir
	if (n > 0 && n < sizeof(texto)) { //sobra 1 byte para o '\0'
		if (copy_from_user(texto, buf, n)) //devolve quantos bytes NÃO copiou
			return -EFAULT;
		texto[n] = '\0'; //copy_from_user não põe o '\0'
		lidos = sscanf(texto, "%d %d %c", &eleitor, &candidato, &sobra); //lixo no fim: 3
	}

	//Daqui até o unlock só um processo por vez mexe na urna
	if (mutex_lock_interruptible(&urna.lock))
		return -ERESTARTSYS;
	urna.stats.escritas++; //conta até os votos recusados
	urna_verifica_prazo(); //voto depois do prazo cai no -EPERM abaixo

	//Validações: a primeira que falhar define o erro
	if (lidos != 2) {
		urna.stats.recusa_formato++;
		ret = -EINVAL; //perror: Invalid argument
	} else if (urna.estado != URNA_ABERTA) {
		urna.stats.recusa_fechada++;
		ret = -EPERM; //perror: Operation not permitted
	} else if (eleitor < 1 || eleitor > urna.max_eleitores) {
		urna.stats.recusa_eleitor++;
		ret = -ERANGE; //perror: Numerical result out of range
	} else if (candidato < 0 || candidato > urna.num_candidatos) {
		urna.stats.recusa_candidato++;
		ret = -EDOM; //perror: Numerical argument out of domain
	} else if (test_and_set_bit(eleitor - 1, urna.eleitores)) { //liga e devolve o bit antigo
		//O bit já era 1: esse eleitor já votou
		urna.stats.recusa_duplicado++;
		ret = -EEXIST; //perror: File exists
	} else {
		//Passou em tudo: conta o voto
		urna.votos[candidato]++; //candidato 0 = branco
		urna.stats.votos_validos++;
		ret = n; //usou todos os n bytes (senão o echo reenvia)
	}

	mutex_unlock(&urna.lock);
	return ret;
}


//Funções que o kernel chama quando alguém usa o /dev/urna
static const struct file_operations urna_fops = {
	.owner = THIS_MODULE, //rmmod é recusado com o /dev/urna aberto
	.open = urna_open,
	.release = urna_release,
	.read = urna_read,
	.write = urna_write,
	.unlocked_ioctl = urna_ioctl,
};

/*
Carrega o módulo (insmod). Valida os parâmetros, inicializa a urna FECHADA,
aloca o bitmap de eleitores, registra o char device, cria o /dev/urna e o /proc/urna.
Se um passo falhar, desfaz os anteriores (goto para os rótulos erro_*).
Entrada: nenhuma (usa os parâmetros candidatos, max_eleitores e periodo)
Saída: 0 se carregou, -EINVAL parâmetro inválido, -ENOMEM sem memória
       ou o erro devolvido pela função do kernel que falhou
*/
static int __init urna_init(void)
{
	int ret;

	//Valida os parâmetros antes de alocar qualquer coisa
	if (candidatos < 2 || candidatos > MAX_CANDIDATOS) {
		pr_err("urna: candidatos tem que ser de 2 a %d\n", MAX_CANDIDATOS);
		return -EINVAL;
	}
	if (max_eleitores < 1 || max_eleitores > 1000000) {
		pr_err("urna: max_eleitores tem que ser de 1 a 1000000\n");
		return -EINVAL;
	}
	if(periodo < 0 || periodo > MAX_PERIODO){
		pr_err("urna: periodo tem que ser de 0 a %d segundos\n",  MAX_PERIODO);
		return -EINVAL;
	}

	//Estado inicial da urna (votos e stats já começam em 0 porque a variável é global)
	urna.estado = URNA_FECHADA;
	urna.num_candidatos = candidatos;
	urna.max_eleitores = max_eleitores;
	urna.periodo_s = periodo;
	mutex_init(&urna.lock);

	//Um bit por eleitor, todos começam em 0 (não votou)
	urna.eleitores = bitmap_zalloc(max_eleitores, GFP_KERNEL); //GFP_KERNEL: pode dormir
	if (!urna.eleitores)
		return -ENOMEM;

	//Pede ao kernel um major livre, com 1 minor
	ret = alloc_chrdev_region(&urna.devnum, 0, 1, "urna"); //0: primeiro minor; 1: quantos
	if (ret < 0)
		goto erro_bitmap;

	//Liga o major/minor às nossas funções
	cdev_init(&urna.cdev, &urna_fops);
	urna.cdev.owner = THIS_MODULE;
	ret = cdev_add(&urna.cdev, urna.devnum, 1); //daqui em diante o open já pode chegar
	if (ret < 0)
		goto erro_regiao;

	//Classe + device fazem o udev criar o /dev/urna
	urna.classe = class_create("urna"); //desde o kernel 6.4 recebe só o nome
	if (IS_ERR(urna.classe)) {
		ret = PTR_ERR(urna.classe);
		goto erro_cdev;
	}

	urna.dispositivo = device_create(urna.classe, NULL, urna.devnum, NULL, "urna");
	if (IS_ERR(urna.dispositivo)) {
		ret = PTR_ERR(urna.dispositivo);
		goto erro_classe;
	}

	//Por último o /proc/urna (urna_proc.c)
	ret = urna_proc_criar();
	if (ret < 0) goto erro_dispositivo;

	pr_info("urna: carregada, major %d minor %d, %d candidatos e %d eleitores\n",
		MAJOR(urna.devnum), MINOR(urna.devnum), candidatos, max_eleitores);
	return 0;

	//Se algo falhou, desfaz só o que já foi feito, na ordem inversa
erro_dispositivo:
	device_destroy(urna.classe, urna.devnum);
erro_classe:
	class_destroy(urna.classe);
erro_cdev:
	cdev_del(&urna.cdev);
erro_regiao:
	unregister_chrdev_region(urna.devnum, 1);
erro_bitmap:
	bitmap_free(urna.eleitores);
	return ret;
}

/*
Descarrega o módulo (rmmod). Remove o /proc/urna e o /dev/urna e libera
tudo que o urna_init alocou, para não sobrar nada no kernel.
Entrada: nenhuma
Saída: nenhuma
*/
static void __exit urna_exit(void)
{
	//Ordem inversa do init
	urna_proc_remover();
	device_destroy(urna.classe, urna.devnum);
	class_destroy(urna.classe);
	cdev_del(&urna.cdev);
	unregister_chrdev_region(urna.devnum, 1);
	bitmap_free(urna.eleitores);
	pr_info("urna: modulo removido\n");
}

//Diz ao kernel quais funções rodam no insmod e no rmmod
module_init(urna_init);
module_exit(urna_exit);
