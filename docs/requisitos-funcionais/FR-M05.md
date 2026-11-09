# FR-M05 — Leitura inválida 

## Requisito

Quando uma leitura de sensor for inválida (por exemplo, fotodiodo desconectado), o sistema deve marcá-la explicitamente como inválida. Sob nenhuma circunstância uma leitura inválida deve ser convertida ou interpretada como o valor zero, pois isso poderia mascarar uma falha de sensor.

## Verificação

ensaio: fotodiodo desconectado
