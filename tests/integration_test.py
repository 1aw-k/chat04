import json
import socket
import time


HOST = "127.0.0.1"
PORT = 8888


class ChatClient:
    def __init__(self, username):
        self.username = username
        self.socket = socket.create_connection((HOST, PORT), timeout=2)
        self.socket.setblocking(False)
        self.buffer = b""
        self.history = []

    def send(self, message):
        payload = (json.dumps(message, ensure_ascii=False) + "\n").encode("utf-8")
        self.socket.sendall(payload)

    def login(self):
        self.send({"type": "login", "username": self.username})
        messages = self.read_for(0.5)
        if not any(m.get("type") == "login_ok" for m in messages):
            raise AssertionError(f"{self.username} did not receive login_ok: {messages}")
        return messages

    def _read_available(self):
        while True:
            try:
                chunk = self.socket.recv(65536)
            except BlockingIOError:
                break
            if not chunk:
                break
            self.buffer += chunk

        messages = []
        while b"\n" in self.buffer:
            line, self.buffer = self.buffer.split(b"\n", 1)
            line = line.strip()
            if line:
                messages.append(json.loads(line.decode("utf-8")))
        return messages

    def read_for(self, duration):
        deadline = time.monotonic() + duration
        messages = []
        while time.monotonic() < deadline:
            messages.extend(self._read_available())
            time.sleep(0.01)
        self.history.extend(messages)
        return messages

    def latest_users(self):
        return users_from(self.history)

    def close(self):
        try:
            self.socket.close()
        except OSError:
            pass


def users_from(messages):
    for message in reversed(messages):
        if message.get("type") == "userlist":
            return message.get("userlist", [])
    return None


def main():
    alice = ChatClient("alice")
    bob = ChatClient("bob")
    carol = ChatClient("carol")

    try:
        alice.login()
        bob.login()
        carol.login()

        alice.read_for(0.3)
        bob.read_for(0.3)
        carol.read_for(0.3)
        assert alice.latest_users() == ["alice", "bob", "carol"], alice.history
        assert bob.latest_users() == ["alice", "bob", "carol"], bob.history
        assert carol.latest_users() == ["alice", "bob", "carol"], carol.history

        alice.send({"type": "message", "text": "大家好"})
        alice_messages = alice.read_for(0.3)
        bob_messages = bob.read_for(0.3)
        carol_messages = carol.read_for(0.3)
        for name, messages in (
            ("alice", alice_messages),
            ("bob", bob_messages),
            ("carol", carol_messages),
        ):
            broadcast = [
                m for m in messages
                if m.get("type") == "message"
                and m.get("sender") == "alice"
                and m.get("text") == "大家好"
            ]
            assert len(broadcast) == 1, (name, messages)

        alice.send({"type": "message", "target": "bob", "text": "只发给bob"})
        alice_messages = alice.read_for(0.3)
        bob_messages = bob.read_for(0.3)
        carol_messages = carol.read_for(0.3)
        assert any(m.get("private") and m.get("target") == "bob"
                   for m in bob_messages), bob_messages
        assert any(m.get("private") and m.get("target") == "bob"
                   for m in alice_messages), alice_messages
        assert not any(m.get("private") for m in carol_messages), carol_messages

        carol.socket.sendall(b"not-json\n")
        error_messages = carol.read_for(0.3)
        assert any(m.get("type") == "error" for m in error_messages), error_messages

        carol.close()
        alice.read_for(0.4)
        bob.read_for(0.4)
        assert alice.latest_users() == ["alice", "bob"], alice.history
        assert bob.latest_users() == ["alice", "bob"], bob.history

        print("PASS: 3 clients, broadcast, private message, malformed JSON, "
              "abnormal disconnect, and user-list synchronization")
    finally:
        alice.close()
        bob.close()
        carol.close()


if __name__ == "__main__":
    main()
