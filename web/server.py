# -*- coding: utf-8 -*-
"""
ESP01S 数据上报服务端
- POST /api/report   ESP01S 上报数据（JSON / 表单 / 纯文本均可），保存到 SQLite
- GET  /api/reports  查询最近上报记录（供页面 AJAX 刷新）
- GET  /             上报数据展示页面

启动:  python server.py    （监听 0.0.0.0:8080）
"""
import json
import os
import sqlite3
import datetime

from flask import Flask, request, jsonify, render_template, g

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
DB_PATH = os.path.join(BASE_DIR, "reports.db")
DATABASE_NAME = "esp_report.db"   # 供外部工具查看的提示性名称

app = Flask(__name__)


# ---------------- 数据库 ----------------
def get_db():
    db = getattr(g, "_database", None)
    if db is None:
        db = g._database = sqlite3.connect(DB_PATH)
        db.row_factory = sqlite3.Row
    return db


@app.teardown_appcontext
def close_db(_exc):
    db = getattr(g, "_database", None)
    if db is not None:
        db.close()


def init_db():
    db = sqlite3.connect(DB_PATH)
    db.execute(
        """
        CREATE TABLE IF NOT EXISTS reports (
            id          INTEGER PRIMARY KEY AUTOINCREMENT,
            report_time TEXT NOT NULL,              -- 服务器收到上报的时间
            device_id   TEXT DEFAULT 'esp01s',      -- 设备标识
            event       TEXT DEFAULT '',            -- 事件
            detail      TEXT DEFAULT ''             -- 其他/详情，后续完善
        )
        """
    )
    db.execute(
        """
        CREATE TABLE IF NOT EXISTS device_state (
            device_id  TEXT PRIMARY KEY,            -- 设备标识
            led        INTEGER DEFAULT 0,           -- LED 期望状态 0/1
            buzzer     INTEGER DEFAULT 0,           -- 蜂鸣器期望状态 0/1
            updated_at TEXT                        -- 最后一次状态更新时间
        )
        """
    )
    db.commit()
    db.close()


# ---------------- 接口 ----------------
@app.route("/api/report", methods=["POST"])
def api_report():
    """
    ESP01S 上报接口，兼容三种请求体：
    1. JSON:        {"device":"esp01s","event":"ALARM","detail":"PIR触发"}
    2. 表单/url:    event=ALARM&detail=PIR&device=esp01s
    3. 纯文本:      原样存入 detail，event 记为 RAW
    """
    device_id = "esp01s"
    event = ""
    detail = ""

    raw = request.get_data(as_text=True) or ""

    if request.is_json:
        data = request.get_json(silent=True) or {}
        device_id = str(data.get("device", device_id))
        event = str(data.get("event", ""))
        detail = str(data.get("detail", ""))
    elif raw.strip().startswith("{"):
        try:
            data = json.loads(raw)
            device_id = str(data.get("device", device_id))
            event = str(data.get("event", ""))
            detail = str(data.get("detail", ""))
        except (ValueError, AttributeError):
            detail = raw.strip()
    elif "=" in raw or request.form:
        form = request.form if request.form else _parse_urlencoded(raw)
        device_id = str(form.get("device", device_id))
        event = str(form.get("event", ""))
        detail = str(form.get("detail", ""))
    else:
        event = "RAW"
        detail = raw.strip()

    if not (event or detail):
        return jsonify({"code": 1, "msg": "empty payload"}), 400

    report_time = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    db = get_db()
    db.execute(
        "INSERT INTO reports (report_time, device_id, event, detail) VALUES (?, ?, ?, ?)",
        (report_time, device_id, event, detail),
    )
    db.commit()

    app.logger.info("report: %s | %s | %s | %s", report_time, device_id, event, detail)
    return jsonify({"code": 0, "msg": "ok"})


def _parse_urlencoded(raw):
    from urllib.parse import parse_qs
    parsed = parse_qs(raw.strip())
    return {k: v[0] for k, v in parsed.items()}


@app.route("/api/reports", methods=["GET"])
def api_reports():
    limit = request.args.get("limit", default=100, type=int)
    limit = max(1, min(limit, 1000))
    db = get_db()
    rows = db.execute(
        "SELECT id, report_time, device_id, event, detail "
        "FROM reports ORDER BY id DESC LIMIT ?",
        (limit,),
    ).fetchall()
    return jsonify({"code": 0, "data": [dict(r) for r in rows]})


def _now_str():
    return datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")


@app.route("/api/state", methods=["GET"])
def api_state():
    """
    设备轮询接口：ESP01S 定时 GET 拉取自己的期望控制状态。
    请求:  GET /api/state?device=esp01s
    返回:  {"code":0,"data":{"device":"esp01s","led":0,"buzzer":1,"updated_at":"..."}}
    """
    device = request.args.get("device", default="esp01s")
    db = get_db()
    row = db.execute(
        "SELECT led, buzzer, updated_at FROM device_state WHERE device_id = ?",
        (device,),
    ).fetchone()

    if row is None:
        # 首次查询：建立默认全关状态
        now = _now_str()
        db.execute(
            "INSERT INTO device_state (device_id, led, buzzer, updated_at) "
            "VALUES (?, 0, 0, ?)",
            (device, now),
        )
        db.commit()
        data = {"device": device, "led": 0, "buzzer": 0, "updated_at": now}
    else:
        data = {
            "device": device,
            "led": row["led"],
            "buzzer": row["buzzer"],
            "updated_at": row["updated_at"],
        }

    return jsonify({"code": 0, "data": data})


@app.route("/api/state", methods=["POST"])
def api_state_set():
    """
    控制下发接口：网页/工具设置某台设备的期望状态。
    请求:  POST /api/state   {"device":"esp01s","led":1,"buzzer":0}
    """
    data = request.get_json(silent=True) or {}
    device = str(data.get("device", "esp01s"))
    now = _now_str()

    db = get_db()
    # 读现有状态（不存在则默认全关），只覆盖请求里带的字段，其余保持不变
    row = db.execute(
        "SELECT led, buzzer FROM device_state WHERE device_id = ?",
        (device,),
    ).fetchone()
    if row is None:
        led, buzzer = 0, 0
    else:
        led, buzzer = row["led"], row["buzzer"]

    if "led" in data:
        led = 1 if data["led"] else 0
    if "buzzer" in data:
        buzzer = 1 if data["buzzer"] else 0

    cur = db.execute(
        "UPDATE device_state SET led = ?, buzzer = ?, updated_at = ? "
        "WHERE device_id = ?",
        (led, buzzer, now, device),
    )
    if cur.rowcount == 0:
        db.execute(
            "INSERT INTO device_state (device_id, led, buzzer, updated_at) "
            "VALUES (?, ?, ?, ?)",
            (device, led, buzzer, now),
        )
    db.commit()

    app.logger.info("state set: %s | led=%d buzzer=%d", device, led, buzzer)
    return jsonify({"code": 0, "msg": "ok", "data": {
        "device": device, "led": led, "buzzer": buzzer}})


@app.route("/")
def index():
    return render_template("index.html")


if __name__ == "__main__":
    init_db()
    # 局域网内可访问，方便 ESP01S 所在路由器下的设备直接上报
    app.run(host="0.0.0.0", port=8080, debug=False)
