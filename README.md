# Placa-base para Controle e Supervisão de um EDFA

## Introdução

Este repositório é o **Projeto-2**: uma placa de controle e supervisão para um **amplificador óptico a fibra dopada a érbio (EDFA)**.

O sistema regula a corrente e a temperatura do laser de bombeio, mede a potência óptica de entrada e saída, calcula o ganho do amplificador, grava uma série temporal de medições e exibe tudo em uma interface local (painel TFT) ou remota (navegador).

---

## Estrutura do repositório

```text
Projeto-2/
├── docs/              # Arquitetura, contratos e decisões
├── firmware/          # Aplicação STM32G431KB (CubeMX, App, testes de host)
├── shared-platform/   # Submódulo: bibliotecas C e Python e contrato de protocolo
├── tests/             # Testes de aceitação (.feature)
├── LICENSE
└── README.md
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

### Comunicação STM32 (UART)

O transporte em uso é UART (USART1, 115200 8N1); a biblioteca SPI permanece
no shared-platform, mas não é utilizada neste projeto (ver
[docs/decisions.md](docs/decisions.md)). O contrato de bytes, comandos e sincronismo está em
[shared-platform/protocol/README.md](shared-platform/protocol/README.md).
A integração reutilizável e os callbacks estão em
[shared-platform/firmware/README.md](shared-platform/firmware/README.md).
O cliente Python reutilizável (Raspberry Pi) e a CLI interativa de teste estão em
[shared-platform/software/README.md](shared-platform/software/README.md).

```bash
cd firmware
cmake --preset Debug
cmake --build --preset Debug
cd ..
cmake -S firmware/tests -B /tmp/projeto2-communication-tests -G Ninja
cmake --build /tmp/projeto2-communication-tests
ctest --test-dir /tmp/projeto2-communication-tests --output-on-failure
```

O build gerado aponta para a instalação local do STM32CubeG4; em outro ambiente,
ajuste os caminhos para a sua instalação do pacote HAL.

#### Teste em hardware

1. Programe `firmware/build/Debug/EDFA.elf` no STM32G431KB. Use níveis lógicos
   de 3,3 V e GND comum: PA9 (D1, TX do STM32) ao RX do host e PA10 (D0, RX do
   STM32) ao TX do host. A USART2/VCP do ST-LINK é exclusiva para log.
2. Abra um conversor USB-serial em 115200 8N1, sem controle de fluxo.
3. Envie os frames de `shared-platform/protocol/test_vectors/frames_uart.csv`
   (por exemplo PING `a5010100c89d`) e confira ACK, CRC e sequência. O cliente
   Python para UART no Raspberry Pi (`uart_cli.py`) está descrito em
   [shared-platform/software/README.md](shared-platform/software/README.md).
4. Envie frame com CRC inválido e confira NAK `01`, seguido por PING válido.
   Teste fragmentos byte a byte, vários frames seguidos e frame incompleto
   (abandonado após 50 ms). Observe TX/RX com analisador lógico.

Nenhum destes testes de hardware é executado pelos testes host simulados.

### Como rodar os testes

- Firmware (host, C): o bloco `cmake` da seção acima.
- Biblioteca Python e compatibilidade C/Python: ver
  [shared-platform/software/README.md](shared-platform/software/README.md#testes).

---

## Licença

Este projeto está sob a licença definida em [`LICENSE`](./LICENSE).

---

