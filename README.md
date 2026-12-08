# Placa-base para Controle e Supervisão de um EDFA

## Introdução

Este repositório é o **Projeto-2**: uma placa de controle e supervisão para um **amplificador óptico a fibra dopada a érbio (EDFA)**.

O sistema regula a corrente e a temperatura do laser de bombeio, mede a potência óptica de entrada e saída, calcula o ganho do amplificador, grava uma série temporal de medições e exibe tudo em uma interface local (painel TFT) ou remota (navegador).

---

## Estrutura do repositório

```text
Projeto-2/
├── .github/workflows/    # CI/CD 
├── docs/                 # Documentação completa do projeto 
├── src/                  # Código-fonte 
├── tests/                # Testes 
├── LICENSE               # Licença do projeto
└── README.md             # Este arquivo
```

---

## Como começar

1. Clone este repositório:
   ```bash
   git clone https://github.com/seu-usuario/Projeto-2.git
   cd Projeto-2
   ```

---

## Desenvolvimento

### Comunicação SPI STM32

O contrato de bytes, comandos, READY e recuperação está em
[shared-platform/protocol/README.md](shared-platform/protocol/README.md).
A integração reutilizável e os callbacks estão em
[shared-platform/firmware/README.md](shared-platform/firmware/README.md).

```bash
cd firmware
cmake --preset Debug
cmake --build --preset Debug
cd ..
cmake -S firmware/tests -B /tmp/projeto2-communication-tests -G Ninja
cmake --build /tmp/projeto2-communication-tests
ctest --test-dir /tmp/projeto2-communication-tests --output-on-failure
```

O build gerado atualmente aponta para a instalação local do STM32CubeG4; outro
ambiente precisa ajustar os caminhos gerados para sua instalação do pacote HAL.
Os arquivos de firmware e do submódulo devem ser adicionados e versionados nos
respectivos repositórios; depois, registre o novo commit do submódulo no projeto.

#### Teste em hardware

1. Programe `firmware/build/Debug/EDFA.elf` no STM32G431KB. Use níveis lógicos
   de 3,3 V e GND comum: PA15/NSS ao CE do Pi, PB3/SCK ao SCLK,
   PB4/MISO ao MISO, PB5/MOSI ao MOSI e PB0/READY a uma entrada GPIO do Pi.
   Não conecte saídas entre si e confira a pinagem da placa antes de energizar.
2. No Pi habilite SPI e configure 8 bits, MSB primeiro e modo 0. Comece com
   frequência baixa, por exemplo 100 kHz; a frequência máxima ainda precisa
   ser validada na placa. Aguarde o boot antes de iniciar.
3. Envie o vetor PING de 38 bytes do contrato sob NSS; aguarde READY subir,
   leia 38 bytes com zeros no MOSI sob NSS, valide ACK, CRC e sequência e
   aguarde READY baixar. Repita com SET/GET para cada malha e setpoint.
4. Envie frame com CRC inválido e confira NAK `01`, seguido por PING válido.
   Experimente interrupção parcial com NSS liberado e ressincronize conforme o
   contrato. Se o estado de sincronização for incerto, reinicialize o STM32.
   Observe NSS, SCK e READY com analisador lógico para verificar a temporização.

Nenhum destes testes de hardware é executado pelos testes host simulados.

### Como Rodar os Testes

```bash
cd Projeto-2
python -m venv .env
source .env/bin/activate
pip install -e ".[dev]"
pytest -v
```

---

## Licença

Este projeto está sob a licença definida em [`LICENSE`](./LICENSE).

---

