"""Check the same serial requests used by the browser against a fresh guest."""
from server import Guest

vm = Guest()
try:
    def api(op, **fields):
        return vm.request(dict(op=op, **fields))

    assert api("state")["tasks"]
    api("cmd", line="cd Desktop")
    assert api("state")["cwd"] == "/Desktop"
    api("cmd", line="touch note")
    path = "/Desktop/note"
    note = api("read", path=path)
    api("save", path=path, text="hello", original=note["text"], originalVersion=note["version"])
    assert "hello" in api("cmd", line="cat note")
    api("mkdir", path="/Desktop/sub")
    api("cd", path="/Desktop/sub")
    assert "/Desktop/sub" in api("cmd", line="pwd")
    print("PASS Desktop, task state, shell and graphical file operations")
finally:
    vm.close()
