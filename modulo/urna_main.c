/*
Descrição: Núcleo do driver da urna eletrônica. Carrega e descarrega o módulo,
cria o /dev/urna e trata open, release, read e write.

Autor: Pedro Tardivo
*/

#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/bitmap.h>
#include "urna_internal.h"

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Driver de uma urna eletronica virtual");

struct urna urna;

//Parâmetros do módulo: sudo insmod urna.ko candidatos=4
static int candidatos = 3;
module_param(candidatos, int, 0444); //0444: só leitura em /sys/module/urna/parameters
MODULE_PARM_DESC(candidatos, "numero de candidatos (2 a 10)");

static int max_eleitores = 100000;
module_param(max_eleitores, int, 0444);
MODULE_PARM_DESC(max_eleitores, "numero de eleitores (1 a 1000000)");

static int __init urna_init(void)
{
	if (candidatos < 2 || candidatos > MAX_CANDIDATOS) {
		pr_err("urna: candidatos tem que ser de 2 a %d\n", MAX_CANDIDATOS);
		return -EINVAL;
	}
	if (max_eleitores < 1 || max_eleitores > 1000000) {
		pr_err("urna: max_eleitores tem que ser de 1 a 1000000\n");
		return -EINVAL;
	}

	urna.estado = URNA_FECHADA;
	urna.num_candidatos = candidatos;
	urna.max_eleitores = max_eleitores;
	mutex_init(&urna.lock);

	//Um bit por eleitor, todos começam em 0 (não votou)
	urna.eleitores = bitmap_zalloc(max_eleitores, GFP_KERNEL); //GFP_KERNEL: pode dormir
	if (!urna.eleitores)
		return -ENOMEM;

	pr_info("urna: modulo carregado, %d candidatos e %d eleitores\n",
		candidatos, max_eleitores);
	return 0;
}

static void __exit urna_exit(void)
{
	bitmap_free(urna.eleitores);
	pr_info("urna: modulo removido\n");
}

module_init(urna_init);
module_exit(urna_exit);
