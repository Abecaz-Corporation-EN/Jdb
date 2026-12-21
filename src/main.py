"""
Jdb - Database Programming Language
Version: 3.11.0-database

Developed by Abecáz Corporation EN
Core implementation: Python
"""

import argparse
import json
import re
import sys

from pathlib import Path
from datetime import datetime, timezone


# ============================================================
# CONFIGURATION
# ============================================================

LANGUAGE = "Jdb"
VERSION = "3.11.0-database"
EXTENSION = ".db-j"

PACKAGE_EXTENSION = ".pkg-jdatabase"

STORAGE_DIRECTORY = Path("data")
STORAGE_FORMAT = "json"


# ============================================================
# ERRORS
# ============================================================

class JdbError(Exception):
    """Base exception for Jdb."""


class JdbSyntaxError(JdbError):
    """Invalid Jdb syntax."""


class JdbStorageError(JdbError):
    """Storage operation failed."""


class JdbValidationError(JdbError):
    """Invalid database structure."""


# ============================================================
# FLOWGRID
# ============================================================

class FlowGrid:

    def __init__(self):
        self.steps = []
        self.status = "idle"

    def add_step(self, name, operation):
        self.steps.append({
            "name": name,
            "operation": operation
        })

    def execute(self):
        self.status = "running"

        results = []

        try:
            for step in self.steps:
                result = step["operation"]()

                results.append({
                    "name": step["name"],
                    "result": result,
                    "status": "completed"
                })

            self.status = "completed"

            return results

        except Exception:
            self.status = "failed"
            raise

        finally:
            self.steps.clear()


# ============================================================
# VAULTCORE
# ============================================================

class VaultCore:

    def __init__(self, directory=STORAGE_DIRECTORY):
        self.directory = Path(directory)
        self.directory.mkdir(parents=True, exist_ok=True)

    def _get_path(self, database_name):
        if not re.fullmatch(r"[A-Za-z0-9_-]+", database_name):
            raise JdbStorageError("Invalid database name.")

        return self.directory / f"{database_name}.json"

    def create_database(self, database_name):
        path = self._get_path(database_name)

        if path.exists():
            raise JdbStorageError(
                f"Database '{database_name}' already exists."
            )

        database = {
            "name": database_name,
            "version": VERSION,
            "created_at": datetime.now(timezone.utc).isoformat(),
            "tables": {}
        }

        self.save_database(database_name, database)

        return database

    def save_database(self, database_name, database):
        path = self._get_path(database_name)

        temporary_path = path.with_suffix(".tmp")

        try:
            with temporary_path.open(
                "w",
                encoding="utf-8"
            ) as file:

                json.dump(
                    database,
                    file,
                    indent=4,
                    ensure_ascii=False
                )

            temporary_path.replace(path)

        except OSError as error:
            raise JdbStorageError(str(error)) from error

    def load_database(self, database_name):
        path = self._get_path(database_name)

        if not path.exists():
            raise JdbStorageError(
                f"Database '{database_name}' not found."
            )

        try:
            with path.open("r", encoding="utf-8") as file:
                return json.load(file)

        except (OSError, json.JSONDecodeError) as error:
            raise JdbStorageError(str(error)) from error

    def delete_database(self, database_name):
        path = self._get_path(database_name)

        if not path.exists():
            raise JdbStorageError(
                f"Database '{database_name}' not found."
            )

        path.unlink()

    def list_databases(self):
        return [
            path.stem
            for path in self.directory.glob("*.json")
        ]


# ============================================================
# JDB PARSER
# ============================================================

class JdbParser:

    TABLE_PATTERN = re.compile(
        r'\$([A-Za-z_][A-Za-z0-9_]*)\s*\{'
    )

    PROPERTY_PATTERN = re.compile(
        r'"([^"]+)"\s*=\s*"([^"]*)"'
    )

    def parse(self, source):

        tables = {}

        lines = source.splitlines()

        current_table = None

        for line_number, original_line in enumerate(lines, 1):

            line = original_line.strip()

            if not line:
                continue

            if line.startswith("#"):
                continue

            if current_table is None:

                match = self.TABLE_PATTERN.fullmatch(line)

                if match:
                    table_name = match.group(1)

                    if table_name in tables:
                        raise JdbSyntaxError(
                            f"Duplicate table at line {line_number}."
                        )

                    tables[table_name] = {}
                    current_table = table_name
                    continue

                raise JdbSyntaxError(
                    f"Unexpected syntax at line {line_number}."
                )

            if line == "}":
                current_table = None
                continue

            property_match = self.PROPERTY_PATTERN.fullmatch(line)

            if property_match:

                property_name = property_match.group(1)
                property_value = property_match.group(2)

                if property_name in tables[current_table]:
                    raise JdbSyntaxError(
                        f"Duplicate property '{property_name}' "
                        f"at line {line_number}."
                    )

                tables[current_table][property_name] = property_value

                continue

            raise JdbSyntaxError(
                f"Invalid property at line {line_number}."
            )

        if current_table is not None:
            raise JdbSyntaxError(
                f"Table '{current_table}' was not closed."
            )

        return tables


# ============================================================
# JDB VALIDATOR
# ============================================================

class JdbValidator:

    @staticmethod
    def validate(tables):

        if not isinstance(tables, dict):
            raise JdbValidationError(
                "Invalid database structure."
            )

        for table_name, properties in tables.items():

            if not isinstance(table_name, str):
                raise JdbValidationError(
                    "Invalid table name."
                )

            if not isinstance(properties, dict):
                raise JdbValidationError(
                    f"Invalid table '{table_name}'."
                )

            for name, value in properties.items():

                if not isinstance(name, str):
                    raise JdbValidationError(
                        "Invalid property name."
                    )

                if not isinstance(value, str):
                    raise JdbValidationError(
                        f"Invalid value in '{name}'."
                    )

        return True


# ============================================================
# JDB INTERPRETER
# ============================================================

class JdbInterpreter:

    def __init__(self):
        self.parser = JdbParser()
        self.validator = JdbValidator()

    def interpret(self, source):

        tables = self.parser.parse(source)

        self.validator.validate(tables)

        return tables

    def interpret_file(self, filename):

        path = Path(filename)

        if path.suffix != EXTENSION:
            raise JdbError(
                f"Expected a {EXTENSION} file."
            )

        if not path.is_file():
            raise JdbError(
                f"File not found: {filename}"
            )

        try:
            source = path.read_text(encoding="utf-8")
        except OSError as error:
            raise JdbError(str(error)) from error

        return self.interpret(source)


# ============================================================
# JDB DATABASE MANAGER
# ============================================================

class JdbDatabase:

    def __init__(self, name, vault=None):

        self.name = name

        self.vault = vault or VaultCore()

        self.data = None

    def create(self):
        self.data = self.vault.create_database(self.name)
        return self.data

    def load(self):
        self.data = self.vault.load_database(self.name)
        return self.data

    def save(self):

        if self.data is None:
            raise JdbStorageError(
                "No database loaded."
            )

        self.vault.save_database(self.name, self.data)

    def add_table(self, table_name, properties):

        if self.data is None:
            self.load()

        if table_name in self.data["tables"]:
            raise JdbError(
                f"Table '{table_name}' already exists."
            )

        self.data["tables"][table_name] = properties

        self.save()

    def get_table(self, table_name):

        if self.data is None:
            self.load()

        if table_name not in self.data["tables"]:
            raise JdbError(
                f"Table '{table_name}' not found."
            )

        return self.data["tables"][table_name]

    def update_property(
        self,
        table_name,
        property_name,
        value
    ):

        table = self.get_table(table_name)

        if property_name not in table:
            raise JdbError(
                f"Property '{property_name}' not found."
            )

        table[property_name] = str(value)

        self.save()

    def delete_property(self, table_name, property_name):

        table = self.get_table(table_name)

        if property_name not in table:
            raise JdbError(
                f"Property '{property_name}' not found."
            )

        del table[property_name]

        self.save()

    def delete_table(self, table_name):

        if self.data is None:
            self.load()

        if table_name not in self.data["tables"]:
            raise JdbError(
                f"Table '{table_name}' not found."
            )

        del self.data["tables"][table_name]

        self.save()


# ============================================================
# JDB ENGINE
# ============================================================

class JdbEngine:

    def __init__(self):

        self.version = VERSION

        self.interpreter = JdbInterpreter()

        self.vaultcore = VaultCore()

        self.flowgrid = FlowGrid()

    def execute_file(self, filename):

        path = Path(filename)

        database_name = path.stem

        results = {}

        self.flowgrid.add_step(
            "Interpretation",
            lambda: self.interpreter.interpret_file(path)
        )

        self.flowgrid.add_step(
            "Storage",
            lambda: self._store(database_name, results)
        )

        execution = self.flowgrid.execute()

        return {
            "database": database_name,
            "execution": execution,
            "tables": results["tables"]
        }

    def _store(self, database_name, results):

        tables = self.interpreter.interpret_file(
            f"{database_name}{EXTENSION}"
        )

        self.interpreter.validator.validate(tables)

        database = {
            "name": database_name,
            "version": VERSION,
            "created_at": datetime.now(
                timezone.utc
            ).isoformat(),
            "tables": tables
        }

        self.vaultcore.save_database(
            database_name,
            database
        )

        results["tables"] = tables

        return "Storage completed."


# ============================================================
# COMMAND LINE INTERFACE
# ============================================================

def print_banner():

    print("=" * 42)
    print(f"{LANGUAGE} {VERSION}")
    print("Database Programming Language")
    print("Abecáz Corporation EN")
    print("=" * 42)


def main():

    argument_parser = argparse.ArgumentParser(
        prog="jdb",
        description="Jdb Database Programming Language"
    )

    argument_parser.add_argument(
        "--version",
        action="version",
        version=VERSION
    )

    argument_parser.add_argument(
        "file",
        nargs="?",
        help="Jdb source file (.db-j)"
    )

    argument_parser.add_argument(
        "--list-databases",
        action="store_true",
        help="List stored databases"
    )

    arguments = argument_parser.parse_args()

    print_banner()

    try:

        vault = VaultCore()

        if arguments.list_databases:

            databases = vault.list_databases()

            if not databases:
                print("No databases found.")
            else:
                for database in databases:
                    print(database)

            return 0

        if not arguments.file:
            argument_parser.print_help()
            return 0

        engine = JdbEngine()

        result = engine.execute_file(arguments.file)

        print()
        print("Execution completed.")
        print(f"Database: {result['database']}")
        print(f"Tables: {len(result['tables'])}")

        return 0

    except JdbError as error:

        print(
            f"[JDB ERROR] {error}",
            file=sys.stderr
        )

        return 1

    except Exception as error:

        print(
            f"[INTERNAL ERROR] {error}",
            file=sys.stderr
        )

        return 1


# ============================================================
# ENTRY POINT
# ============================================================

if __name__ == "__main__":
    sys.exit(main())
