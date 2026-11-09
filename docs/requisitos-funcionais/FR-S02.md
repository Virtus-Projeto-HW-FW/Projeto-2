# FR-S02 — Corte de segurança independente do firmware

## Requisito

O mecanismo de corte de segurança do laser deve continuar funcionando mesmo quando o STM32 estiver em laço de reinicialização (watchdog travado ou firmware não respondendo). O corte deve ser executado por hardware, independentemente do estado do software do microcontrolador.

## Verificação

ensaio: travar o firmware e violar um comparador
