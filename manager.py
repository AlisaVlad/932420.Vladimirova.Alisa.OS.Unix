import os
import json
import redis
from flask import Flask, jsonify

app = Flask(__name__)
r = redis.Redis(host=os.getenv("REDIS_HOST", "broker"), port=6379, decode_responses=True)

@app.route("/")
def index():
    return jsonify({
        "service": "Distributed Hash Calculator",
        "endpoints": {
            "add_task": "/add/<your_text>",
            "view_results": "/results"
        },
        "queue_length": r.llen("tasks")
    })

@app.route("/add/<text>")
def add_task(text):
    r.rpush("tasks", text)
    return jsonify({"status": "queued", "task": text, "queue_length": r.llen("tasks")})

@app.route("/results")
def get_results():
    raw_results = r.lrange("results", 0, -1)
    parsed = [json.loads(item) for item in raw_results]
    return jsonify({"total_processed": len(parsed), "results": parsed})

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)
