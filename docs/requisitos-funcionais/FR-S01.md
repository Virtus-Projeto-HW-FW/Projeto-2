# FR-S01 — Segurança

## Requisito

O laser permanece desenergizado enquanto qualquer condição da cadeia de segurança estiver violada, **antes de qualquer software executar**.

## Condições de violação da cadeia de segurança

A cadeia de segurança é considerada violada quando qualquer uma das seguintes condições estiver ativa:

- **Tampa de proteção aberta** — o intertravamento físico detecta a tampa fora da posição fechada;
- **Botão de emergência acionado** — o botão de parada de emergência está pressionado/travado;
- **Chave de segurança desarmada** — a chave de habilitação do laser está na posição OFF;
- **Intertravamento de porta da sala/lab** — a porta de acesso à área do laser está aberta;
- **Chave de bancada em posição não autorizada** — a chave de bancada não está na posição que autoriza operação;
- **Condição de hardware do STM32 violada** — qualquer comparador de segurança do firmware/hardware indica falha.

Enquanto qualquer uma dessas condições estiver violada, o laser deve permanecer desenergizado independentemente de qualquer comando de software, e antes que qualquer software tenha chance de executar.

## Verificação

ensaio: tampa aberta com tudo desligado
