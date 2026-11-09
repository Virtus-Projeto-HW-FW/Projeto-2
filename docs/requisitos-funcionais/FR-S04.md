# FR-S04 — Falha retida persiste após sumiço da causa

## Requisito

Uma falha retida (latched fault) não deve se auto-liberar simplesmente porque a condição que a causou desapareceu. O sistema deve manter o estado de falha até que uma ação explícita de limpeza seja executada pelo operador.

## Verificação

ensaio: remover a causa e conferir o estado
