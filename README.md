# Urna Eletrônica Virtual

Projeto da disciplina de Sistemas Operacionais (BCC5002) - UTFPR Campo Mourão.

Módulo do kernel Linux que implementa o driver de um dispositivo virtual: uma urna eletrônica.
Os programas votam e consultam o resultado pelo arquivo `/dev/urna`.

## Como compilar

Precisa estar no Linux (usamos uma VM com Ubuntu) com os headers do kernel instalados:

```
sudo apt install build-essential linux-headers-$(uname -r)
```

Depois:

```
cd modulo
make
sudo insmod urna.ko
sudo dmesg | tail
sudo rmmod urna
```

## Equipe

- 
- 
- 
