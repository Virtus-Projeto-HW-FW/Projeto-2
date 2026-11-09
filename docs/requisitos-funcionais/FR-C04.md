# FR-C04 — Controle do acúmulo de integral sob saturação

## Requisito

O controlador (provavelmente um controlador PID) deve impedir o acúmulo do termo integral quando o atuador estiver saturado (anti-windup). Quando o controlador atingir o limite de sua saída, o termo integral não deve continuar acumulando erro, evitando que o sistema demore a sair da saturação quando a condição mudar.

## Verificação

ensaio: saturar e depois desaturar
