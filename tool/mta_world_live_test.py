#!/usr/bin/env python3
"""Test the opt-in resource against a disposable authorized real MTA server."""
import base64
import json
import os
import time
import urllib.error
import urllib.request
import uuid

BASE = os.environ.get("AURA_WORLD_URL", "http://127.0.0.1:22405/aura_world/v1/")
PORT = int(os.environ.get("AURA_WORLD_GAME_PORT", "22403"))
PASSWORD = os.environ["AURA_TEST_PASSWORD"]


class Actor:
    def __init__(self, account):
        self.account = account
        self.session = uuid.uuid4().hex
        self.seq = 0
        self.cursor = 0

    def send(self, action, status=200, **fields):
        data = {"id": self.session, "port": PORT,
                "seq": self.seq, "cursor": self.cursor, **fields}
        self.seq += 1
        auth = base64.b64encode(f"{self.account}:{PASSWORD}".encode()).decode()
        request = urllib.request.Request(
            BASE + action, json.dumps(data).encode(),
            {"Authorization": "Basic " + auth, "Content-Type": "application/json"},
            method="POST",
        )
        # All requests go to the independently configured disposable endpoint.
        try:
            with urllib.request.urlopen(request, timeout=5) as response:
                code, raw = response.status, response.read(65537)
        except urllib.error.HTTPError as error:
            code, raw = error.code, error.read(65537)
        assert code == status, (action, code, status, raw[:200])
        if status == 200:
            result, = json.loads(raw)
            assert result["id"] == data["id"] and result["seq"] == data["seq"]
            assert result["port"] == PORT and result["api"] == 1
            assert result["dimension"] == 65001 and result["nativePlayers"] == 0
            self.cursor = result["cursor"]
            return result


def row(snapshot, actor_id):
    return next(actor for actor in snapshot["actors"] if actor["id"] == actor_id)


def step(actor, status=200, **fields):
    time.sleep(0.12)
    return actor.send("step", status, dx=fields.pop("dx", 0),
                      dy=fields.pop("dy", 0), **fields)


def main():
    one, two = Actor("aura_test1"), Actor("aura_test2")
    denied = Actor("aura_other")
    denied.send("open", 403)
    wrong = Actor("aura_test1")
    wrong.send("open", 409, port=PORT + 1)
    a = one.send("open")
    id1 = a["localId"]
    duplicate = Actor("aura_test1")
    duplicate.send("open", 409)
    b = two.send("open")
    id2 = b["localId"]
    assert id1 != id2 and len(b["actors"]) == 2
    initial = row(b, id1)
    moved = step(one, dx=1, dy=1, chat="Hello from Aura")
    actual = row(moved, id1)
    assert actual["x"] > initial["x"] and actual["y"] > initial["y"]
    assert 0 < (actual["x"] - initial["x"]) ** 2 + (actual["y"] - initial["y"]) ** 2 <= 1.001
    # Optional local native-boundary fixture, only coordinates and actor IDs.
    # Never write credentials, account names, session IDs or chat.
    fixture = os.environ.get("AURA_WORLD_NATIVE_FIXTURE")
    if fixture:
        with open(fixture, "w", encoding="ascii") as out:
            for snapshot in (a, moved):
                print(snapshot["seq"], snapshot["localId"], len(snapshot["actors"]) * 6, file=out)
                for actor in snapshot["actors"]:
                    print(*(actor[key] for key in ("id", "x", "y", "z", "yaw", "model")), file=out)
    seen = step(two)
    assert row(seen, id1) == actual
    assert seen["chat"] == [{"id": 1, "actor": id1, "text": "Hello from Aura"}]
    assert not step(two)["chat"]
    step(one, 400, dx=2)
    step(one, 400, chat="bad\nmessage")
    step(one, 429, chat="too soon")
    step(one, 409, seq=1)
    assert row(step(two), id1) == actual
    duplicate.send("step", 409, dx=1, dy=0)
    one.send("close", 204)
    assert len(step(two)["actors"]) == 1
    # Drop the client without a close; lease expiry destroys its actual ped.
    time.sleep(16)
    two.send("step", 409, dx=0, dy=0)
    one = Actor("aura_test1")
    reopened = one.send("open")
    assert len(reopened["actors"]) == 1 and not reopened["chat"]
    one.send("close", 204)
    print("PASS: authorized real MTA ped creation, two-account movement and roster, "
          "chat, denied/replayed updates, close and timeout cleanup; no native players.")


if __name__ == "__main__":
    main()
