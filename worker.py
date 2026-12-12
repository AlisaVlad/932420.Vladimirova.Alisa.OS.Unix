import os
import time
import json
import hashlib
import socket
import redis

r = redis.Redis(host=os.getenv("REDIS_HOST", "broker"), port=6379, decode_responses=True)
worker_id = socket.gethostname()

print(f"[Worker {worker_id}] Запущен и ожидает задачи...", flush=True)

while True:
    _, task_data = r.blpop("tasks")
    print(f"[Worker {worker_id}] Взял в работу: {task_data}", flush=True)

    time.sleep(2)
    digest = hashlib.sha256(task_data.encode("utf-8")).hexdigest()

    result_record = json.dumps({
        "input": task_data,
        "sha256": digest,
        "processed_by_container": worker_id
    })
    r.rpush("results", result_record)
    print(f"[Worker {worker_id}] Завершил: {task_data}", flush=True)
