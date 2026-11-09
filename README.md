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

