# Jdb

**Jdb 3.11.0-database**

Jdb é uma linguagem voltada para criação, gerenciamento, organização e manipulação de bancos de dados. Possui sintaxe própria e utiliza a extensão `.db-j`.

## Informações do projeto

| Propriedade | Valor |
|---|---|
| Nome | Jdb |
| Versão | 3.11.0-database |
| Tipo | Database |
| Linguagem principal | Python puro |
| Aplicativo Windows | C++ |
| Aplicativo Android | Kotlin |
| Extensão do código-fonte | `.db-j` |

## Distribuição

A Jdb possui três formatos oficiais de distribuição:

- `.pkg-jdatabase` — Pacote Jdb.
- `.exe` — Aplicativo para Windows.
- `.apk` — Aplicativo para Android.

## Componentes

### VaultCore

Sistema responsável pelo armazenamento e organização dos dados.

### FlowGrid

Sistema responsável pelo gerenciamento de workflows e etapas de execução.

## Sintaxe

A Jdb utiliza uma sintaxe própria baseada em estruturas e propriedades.

## Estrutura básica

Essa é a estrutura **básica** do Jdb (J database)

```text
    $MinhaTabela {
        "propriedade" = "valor"
    }
```

## Exemplos

### 1. Controle de estoque
```text
    $Produtos {
        "produto" = "Folhas A4"
        "quantidade" = "500"
        "unidade" = "folhas"
    }
```
### 2. Controle de clientes

```text
$Usuarios {
    "nome" = "Carlos"
    "idade" = "25"
    "email" = "carlos@email.com"
}
```
### 3. Cadastro de livros

```text
$Livros {
    "titulo" = "Programação Python"
    "autor" = "João"
    "editora" = "Abecáz"
    "quantidade" = "15"
    "disponivel" = "sim"
}
```
## Plataformas

- Windows
- Android

## Desenvolvimento

A implementação principal da linguagem é desenvolvida em Python puro.

Os aplicativos de distribuição são desenvolvidos em:

- C++ para Windows.
- Kotlin para Android.

## Extensões

| Extensão | Utilização |
|---|---|
| `.db-j` | Arquivos de código-fonte |
| `.pkg-jdatabase` | Pacotes Jdb |
| `.exe` | Aplicativo Windows |
| `.apk` | Aplicativo Android |

## Licença

Consulte o arquivo `LICENSE` [Consultar]("https://github.com/Abecaz-Corporation-EN/Jdb/blob/main/LICENSE")
