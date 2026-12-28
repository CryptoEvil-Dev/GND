"""
GND - GND Never Dies
Copyright (C) 2026 Daniil Kulikovsky (CryptoEvil-Dev)

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.
"""

import socket
import time
import argparse
from pathlib import Path

class BenchmarkClient:
    def __init__(self):        
        parser = argparse.ArgumentParser(description="CLI Client for testing perfomance")
        parser.add_argument("-t", "--target", type=str, help="IP:PORT Address")
        parser.add_argument("-c", "--config", type=Path, help="Path for testing config")
        parser.add_argument("-r", "--report", type=Path, help="Path for save benchmark report")

        self.args = parser.parse_args()

    


def main() -> int:
    client = BenchmarkClient()


if __name__ == "__main__":
    exit(main())