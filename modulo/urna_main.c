#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include "urna_internal.h"

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Driver de uma urna eletronica virtual");

struct urna urna;

static int __init urna_init(void)
{
	pr_info("urna: modulo carregado\n");
	return 0;
}

static void __exit urna_exit(void)
{
	pr_info("urna: modulo removido\n");
}

module_init(urna_init);
module_exit(urna_exit);
