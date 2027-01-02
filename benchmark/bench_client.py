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

import argparse
import itertools
import json
import random
import re
import socket
import statistics
import string
import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import asdict, dataclass
from pathlib import Path

RANDOM_PATTERN = re.compile(r"\{\{\s*RANDOM\((\d+)\)\s*\}\}")
SERVER_TIME_RE = re.compile(r"RECIEVED:\s*(\d+)\s*SENDED:\s*(\d+)")
ALPHABET = string.ascii_letters + string.digits


@dataclass
class ExecutionResult:
    """Class for contains one execution result."""
    payload: str
    returned: str
    client_time_sended: int
    client_time_recieved: int
    client_latency_us: int
    server_time_recieved: int = 0
    server_time_sended: int = 0
    server_latency_us: int = 0


class BenchmarkClient:
    def __init__(self):
        parser = argparse.ArgumentParser(description="CLI Client for testing performance")
        parser.add_argument("-t", "--target", type=str, required=True, help="IP:PORT Address")
        parser.add_argument("-c", "--config", type=Path, required=True, help="Path for testing config")
        parser.add_argument("-r", "--report", type=Path, required=True, help="Path for save benchmark report")

        self.args = parser.parse_args()

        if ":" not in self.args.target:
            parser.error(f"Неверный формат --target '{self.args.target}'. Ожидается IP:PORT")

        host, port_str = self.args.target.rsplit(":", 1)
        if not port_str.isdigit() or not (1 <= int(port_str) <= 65535):
            parser.error(f"Неверный порт '{port_str}' в --target")

        self.host: str = host.strip("[]")
        self.port: int = int(port_str)
        self.report_path: Path = self.args.report

        with open(self.args.config, "r", encoding="utf-8") as f:
            data = json.load(f)
            self.stages: list[dict] = data["stages"]

    @staticmethod
    def random_str(count: int) -> str:
        return "".join(random.choices(ALPHABET, k=count))

    def _render_payload(self, template: str) -> str:
        return RANDOM_PATTERN.sub(
            lambda m: self.random_str(int(m.group(1))),
            template,
        )

    def __send(self, task: tuple[str, float]) -> ExecutionResult:
        payload, timeout = task
        raw_payload = payload.encode("utf-8")

        t_send = time.time_ns() // 1000
        with socket.create_connection((self.host, self.port), timeout=timeout) as sock:
            sock.sendall(raw_payload)
            sock.shutdown(socket.SHUT_WR)

            chunks: list[bytes] = []
            while data := sock.recv(1400):
                chunks.append(data)
        t_recv = time.time_ns() // 1000

        returned = b"".join(chunks).decode("utf-8", errors="replace")

        server_recv = 0
        server_send = 0
        server_latency = 0
        if match := SERVER_TIME_RE.search(returned):
            server_recv = int(match.group(1))
            server_send = int(match.group(2))
            server_latency = server_send - server_recv

        return ExecutionResult(
            payload=payload,
            returned=returned,
            client_time_sended=t_send,
            client_time_recieved=t_recv,
            client_latency_us=t_recv - t_send,
            server_time_recieved=server_recv,
            server_time_sended=server_send,
            server_latency_us=server_latency,
        )


    def run_stage(self, index: int) -> list[ExecutionResult]:
        stage = self.stages[index]
        requests_count = int(stage["requests"])
        timeout = float(stage["timeout"])
        templates: list[str] = stage["data"]

        cycled_templates = itertools.islice(itertools.cycle(templates), requests_count)
        tasks = ((self._render_payload(tpl), timeout) for tpl in cycled_templates)

        with ThreadPoolExecutor(max_workers=int(stage["threads"])) as executor:
            results = list(executor.map(self.__send, tasks))

        return results

    def save_report(self, all_results: list[list[ExecutionResult]]) -> None:
        summary = []
        detailed_stages = []

        for idx, (stage_cfg, results) in enumerate(zip(self.stages, all_results)):
            # Считаем полную задержку (RTT) в микросекундах для каждого запроса
            latencies_us = [r.client_latency_us for r in results]
            # Время обработки внутри сервера (если сервер вернул метки)
            server_proc_us = [
                r.server_latency_us
                for r in results
                if r.server_time_sended and r.server_time_recieved
            ]

            stage_summary = {
                "stage": idx,
                "threads": stage_cfg["threads"],
                "requests": len(results),
                "latency_us": {
                    "min": min(latencies_us) if latencies_us else 0,
                    "max": max(latencies_us) if latencies_us else 0,
                    "avg": round(statistics.mean(latencies_us), 2) if latencies_us else 0,
                },
            }

            if server_proc_us:
                stage_summary["server_processing_us"] = {
                    "min": min(server_proc_us),
                    "max": max(server_proc_us),
                    "avg": round(statistics.mean(server_proc_us), 2),
                }

            summary.append(stage_summary)

            # Детальные данные по каждому запросу в шаге
            detailed_stages.append({
                "stage": idx,
                "requests": [asdict(r) for r in results],
            })

        report_data = {
            "target": f"{self.host}:{self.port}",
            "summary": summary,
            "stages": detailed_stages,
        }

        self.report_path.parent.mkdir(parents=True, exist_ok=True)
        with open(self.report_path, "w", encoding="utf-8") as f:
            json.dump(report_data, f, ensure_ascii=False, indent=2)


def main() -> int:
    client = BenchmarkClient()
    all_results: list[list[ExecutionResult]] = []

    for i in range(len(client.stages)):
        results = client.run_stage(i)
        all_results.append(results)
        print(f"Stage {i}: выполнено {len(results)} запросов")

    client.save_report(all_results)
    print(f"Отчёт сохранён в {client.report_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
