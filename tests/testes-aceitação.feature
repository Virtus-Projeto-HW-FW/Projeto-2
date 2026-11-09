Feature: US-S1 - Laser desenergizado enquanto condicao de seguranca violada

  Como operador
  Quero que o laser permaneça desenergizado enquanto qualquer condicao de seguranca estiver violada
  Para que uma falha de montagem ou fiação nao energize o laser

  Requisitos vinculados: FR-S01, FR-S06, FR-S07
  Prioridade: S

  Scenario: Tampas aberta no boot - laser permanece desenergizado
    Dado o sistema desligado
    E a tampa da bandeja esta aberta
    Quando o sistema e alimentado
    Entao o laser permanece desenergizado
    E o estado da maquina e FALHA_RETIDA
    E a causa registrada e INTERTRAVAMENTO

  Scenario: Tampas aberta durante operacao - Enable retirado sem passar por software
    Dado o sistema esta em estado OPERACAO
    E o laser esta energizado
    Quando a tampa da bandeja e aberta
    Entao o sinal Enable e retirado em menos de um ciclo de varredura da cadeia de seguranca
    E o corte nao passa por nenhum software
    E o laser fica desenergizado

  Scenario: Chave de bancada nao contorna intertravamento de tampa
    Dado o CM5 esta desligado
    E a chave de bancada esta girada autorizando OPERACAO
    E a tampa da bandeja esta aberta
    Quando o sistema e avaliado
    Entao o intertravamento de tampa continua sendo exigido
    E o laser permanece desenergizado
    E o sistema nao autoriza OPERACAO

  Scenario: Condicao de seguranca violada com CM5 ausente - modo bancada
    Dado o CM5 esta desligado
    E qualquer condicao da cadeia de seguranca esta violada
    Quando o operador tenta operar
    Entao o laser permanece desenergizado
    E a interface mostra que nao ha painel nem navegador disponivel

Feature: US-C1 - Potencia optica convertida com calibracao versionada

  Como operador
  Quero que a potencia optica seja convertida no firmware com calibracao versionada
  Para que a protecao contra potencia excessiva nao dependa do Linux

  Requisitos vinculados: FR-M01, FR-M04, FR-M06, FR-M07, FR-M08, FR-M09
  Prioridade: S

  Scenario: Firmware inicia com esquema de calibracao divergente - migra e preserva backup
    Dado o esquema de calibracao em vigor tem versão diferente da esperada
    Quando o firmware inicia
    Entao o esquema e migrado
    E o valor anterior e mantido como backup
    E a gravacao e verificada por leitura de volta e comparacao

  Scenario: Interrupcao de energia durante migracao de calibracao
    Dado uma migracao de esquema de calibracao esta em andamento
    Quando a energia e cortada no meio da migracao
    E o firmware inicia de novo
    Entao o sistema chega a um estado legivel
    E nao perde a calibracao anterior

  Scenario: Leitura invalida nao e convertida em zero
    Dado um fotodiodo esta desconectado
    Quando uma amostra e gravada
    Entao o canal correspondente consta em leitura_invalida
    E a amostra nao contem zero naquele campo

Feature: US-D1 - Distinguir valor nao mudou de sistema parou de medir

  Como operador
  Quero distinguir o valor nao mudou do sistema parou de medir
  Para nao tomar uma serie congelada por uma serie estable

  Requisitos vinculados: FR-U05, FR-U06, FR-U07
  Prioridade: S

  Scenario: Daemon parou - estado e DESCONHECIDO e sem dados recentes
    Dado o daemon parou
    Quando a interface e consultada
    Entao estado_maquina e DESCONHECIDO
    E tem_dados_recentes e falso

  Scenario: Link perdido - nenhum numero apresentado como valor atual
    Dado o link esta perdido
    Quando a interface e consultada
    Entao nenhum numero de grandeza e apresentado como valor atual

  Scenario: Parar o daemon - distinguir valor nao mudou de sistema parou
    Dado o sistema esta medindo valores estaveis
    Quando o daemon para
    Entao o sistema indica que parou de medir
    E nao apresenta a ultima leitura como valor atual

Feature: US-V1 - Painel com grandezas de operacao

  Como operador em bancada
  Quero um painel com as grandezas de operacao
  Para operar sem depender de navegador

  Requisitos vinculados: FR-U03, FR-U04
  Prioridade: S

  Scenario: Painel mostra os dez campos de operacao
    Dado o sistema esta operando
    Quando o painel local e exibido
    Entao o painel mostra os dez campos de operacao

  Scenario: Painel e navegador apresentam a mesma instancia da projetacao
    Dado o sistema esta operando
    Quando o painel e o navegador sao lidos no mesmo instante
    Entao ambos apresentam o mesmo objeto de projetacao
    E nao duas copias

Feature: FR-K01 - Comando pedido com confirmacao explicita

  Como operador
  Quero que o comando seja pedido e sua confirmacao esperada explicitamente
  Para que um pedido nao confirmado nao mude o estado local

  Requisitos vinculados: FR-K01, FR-K02, FR-K03
  Prioridade: S

  Scenario: Comando INICIAR sem resposta - estado local nao muda
    Dado o sistema esta aguardando confirmacao
    Quando o comando INICIAR e enviado
    E nao ha resposta de confirmacao
    Entao o estado local nao muda

  Scenario: Comando PARAR - transicao refletida no estado
    Dado o sistema esta em estado OPERACAO
    Quando o comando PARAR e enviado e confirmado
    Entao operacao_autorizada reflete o fato consumado
    E o estado transicao para parado

Feature: US-M1 - Atualizar firmware por DFU sobre USB

  Como desenvolvedor
  Quero atualizar o firmware por DFU sobre USB
  Para comissionar sem risco de deixar a placa inutilizavel

  Requisitos vinculados: FR-A01, FR-A02
  Prioridade: S

  Scenario: Gravacao e reexecucao apos DFU
    Dado uma nova versao de firmware e gravada por DFU sobre USB
    Quando o equipamento e reenergizado
    Entao o firmware e reexecutado com sucesso

  Scenario: Interrupcao durante DFU nao deixa placa indeterminada
    Dado uma gravacao de firmware por DFU esta em andamento
    Quando a gravacao e interrompida
    E o equipamento e reenergizado
    Entao o equipamento chega a um estado conhecido
    E nao a um estado indeterminado
