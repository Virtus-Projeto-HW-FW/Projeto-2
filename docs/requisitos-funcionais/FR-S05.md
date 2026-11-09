# FR-S05 — Limpeza de falha retida requer confirmação e auto-teste

## Requisito

O procedimento de limpeza de uma falha retida não deve ser automático. Ele deve exigir uma confirmação explícita do operador e, após confirmado, o sistema deve executar um auto-teste antes de considerar a falha limpa e retornar ao estado normal de operação.

## Verificação

ensaio: `LIMPAR` e conferir que reexecutou auto-teste
