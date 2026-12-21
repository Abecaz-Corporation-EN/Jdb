import json
import tempfile
import unittest

from pathlib import Path

from src.main import (
    VERSION,
    EXTENSION,
    JdbParser,
    JdbValidator,
    JdbInterpreter,
    VaultCore,
    FlowGrid,
    JdbError,
    JdbSyntaxError,
)


class TestJdb(unittest.TestCase):

    def setUp(self):
        self.parser = JdbParser()
        self.interpreter = JdbInterpreter()

    def test_version(self):
        self.assertEqual(VERSION, "3.11.0-database")

    def test_extension(self):
        self.assertEqual(EXTENSION, ".db-j")

    def test_parse_table(self):
        source = '''$Usuarios {
    "nome" = "Carlos"
    "idade" = "25"
}'''

        result = self.parser.parse(source)

        self.assertEqual(result["Usuarios"]["nome"], "Carlos")
        self.assertEqual(result["Usuarios"]["idade"], "25")

    def test_parse_multiple_tables(self):
        source = '''$Usuarios {
    "nome" = "Carlos"
}
$Produtos {
    "produto" = "Folhas A4"
}'''

        result = self.parser.parse(source)

        self.assertIn("Usuarios", result)
        self.assertIn("Produtos", result)

    def test_invalid_syntax(self):
        source = '''$Usuarios {
    nome = "Carlos"
}'''

        with self.assertRaises(JdbSyntaxError):
            self.parser.parse(source)

    def test_unclosed_table(self):
        source = '''$Usuarios {
    "nome" = "Carlos"'''

        with self.assertRaises(JdbSyntaxError):
            self.parser.parse(source)

    def test_duplicate_table(self):
        source = '''$Usuarios {
    "nome" = "Carlos"
}
$Usuarios {
    "nome" = "João"
}'''

        with self.assertRaises(JdbSyntaxError):
            self.parser.parse(source)

    def test_duplicate_property(self):
        source = '''$Usuarios {
    "nome" = "Carlos"
    "nome" = "João"
}'''

        with self.assertRaises(JdbSyntaxError):
            self.parser.parse(source)

    def test_validator(self):
        tables = {
            "Usuarios": {
                "nome": "Carlos",
                "idade": "25"
            }
        }

        self.assertTrue(JdbValidator.validate(tables))

    def test_interpreter(self):
        source = '''$Livros {
    "titulo" = "Programação Python"
    "autor" = "João"
}'''

        result = self.interpreter.interpret(source)

        self.assertEqual(
            result["Livros"]["titulo"],
            "Programação Python"
        )

    def test_vaultcore(self):
        with tempfile.TemporaryDirectory() as directory:
            vault = VaultCore(directory)
            vault.create_database("teste")

            database = vault.load_database("teste")

            self.assertEqual(database["name"], "teste")

    def test_vaultcore_save(self):
        with tempfile.TemporaryDirectory() as directory:
            vault = VaultCore(directory)

            database = {
                "name": "teste",
                "version": VERSION,
                "tables": {}
            }

            vault.save_database("teste", database)

            loaded = vault.load_database("teste")

            self.assertEqual(loaded, database)

    def test_flowgrid(self):
        flow = FlowGrid()

        flow.add_step("Teste", lambda: "completed")

        results = flow.execute()

        self.assertEqual(results[0]["result"], "completed")
        self.assertEqual(flow.status, "completed")


if __name__ == "__main__":
    unittest.main()
