"""Assertions against the real serial stream. Keep the normal image free of test tasks."""
import re


def check_services(command):
    mmu = command("mmu")
    assert b"MMU=on TTBR0=40a00000" in mmu and b"guard fault" in mmu, mmu
    for name, perms in [(b"text", b"R-X"), (b"rodata", b"R--"), (b"heap", b"RW-"), (b"uart", b"RW-"), (b"gic", b"RW-")]:
        row = re.search(name + rb" " + perms + rb" VA=(\w+) PA=(\w+)", mmu)
        assert row and row[1] == row[2], mmu
    print("PASS MMU, kernel permissions, device mapping and guard page")

    def heap():
        reply = command("free")
        numbers = {k: int(v) for k, v in re.findall(rb"(\w+)=(\d+)", reply)}
        assert numbers[b"total"] == numbers[b"used"] + numbers[b"free"] == 262144
        assert numbers[b"peak"] >= numbers[b"used"]
        return numbers[b"used"], numbers[b"blocks"], numbers[b"largest"]

    base = heap()
    assert b"protected task" in command("kill 0")
    assert b"protected task" in command("prio 1 2")
    assert b"usage" in command("create job 63")
    assert b"usage" in command("kill 4294967296")
    assert b"invalid pid" in command("kill 4294967295")
    pid = int(re.search(rb"created pid=(\d+)", command("create alpha 25"))[1])
    assert heap()[0] > base[0]
    assert b"priority=6" in command(f"prio {pid} 6")
    assert re.search(rb"alpha\t(SLEEP|READY)\t6\t6", command("ps"))
    assert b"killed" in command(f"kill {pid}")
    assert heap() == base
    other = int(re.search(rb"created pid=(\d+)", command("create beta"))[1])
    assert other != pid
    assert b"invalid pid" in command(f"kill {pid}")
    assert b"invalid pid" in command(f"prio {pid} 0")
    assert b"beta" in command("ps")
    assert b"killed" in command(f"kill {other}")
    assert heap() == base
    print("PASS create, ps, priority, kill, protected and stale PID, stack reclaim")

    assert b"not found" in command("touch a/b")
    assert b"not found" in command("cat note")
    assert b"ok" in command("touch note")
    assert b"0\tnote" in command("ls")
    assert b"ok" in command("write note hello world")
    assert b"ok" in command("append note !")
    assert b"ok" in command("touch note")
    assert b"hello world!" in command("cat note")
    assert b"12\tnote" in command("ls")
    assert heap()[0] > base[0]
    assert b"ok" in command("write note new")
    assert b"\nnew\n" in command("cat note")
    assert b"ok" in command("rm note")
    assert b"not found" in command("rm note")
    assert heap() == base
    print("PASS RAM files, append, overwrite, list, read and space recovery")

    assert b"/" in command("pwd")
    assert b"ok" in command("mkdir docs")
    assert b"already exists" in command("mkdir docs")
    assert b"is a directory" in command("cat docs")
    assert b"is a directory" in command("rm docs")
    assert b"DIR\tdocs/" in command("ls")
    assert b"ok" in command("mkdir -p docs/sub/deep")
    assert b"/docs/sub/deep" in command("cd docs/sub/../sub/./deep")
    assert b"/docs/sub/deep" in command("pwd")
    assert b"ok" in command("write report.txt hi")
    assert b"hi" in command("cat /docs/sub/deep/report.txt")
    assert b"ok" in command("write ../../top.txt root-ish")
    assert b"root-ish" in command("cat /docs/top.txt")
    assert b"busy" in command("rmdir /docs/sub/deep")
    assert b"busy" in command("rm -r /docs")
    assert b"/docs" in command("cd /docs")
    assert b"directory not empty" in command("rmdir sub")
    assert b"ok" in command("mv sub/deep/report.txt /docs/renamed.txt")
    assert b"hi" in command("cat renamed.txt")
    assert b"invalid path" in command("mv /docs /docs/sub")
    tree = command("tree /")
    assert b"docs/" in tree and b"renamed.txt (2)" in tree and b"top.txt (8)" in tree, tree
    st = command("stat /docs/renamed.txt")
    assert b"file /docs/renamed.txt bytes=2" in st, st
    assert b"\n/\n" in command("cd /")
    assert b"ok" in command("rm -r /docs")
    assert b"not found" in command("stat /docs")
    assert heap() == base
    print("PASS hierarchical directories, path resolution (., .., //), mv, tree, stat, rmdir, rm -r")

    for i in range(63):
        assert b"ok" in command(f"touch f{i}")
    assert b"directory full" in command("touch extra")
    assert b"ok" in command("rm f0")
    assert b"ok" in command("write extra reused")
    assert b"reused" in command("cat extra")
    assert b"ok" in command("rm extra")
    for i in range(1, 63):
        assert b"ok" in command(f"rm f{i}")
    assert heap() == base
    print("PASS full node table (63 entries) and slot reuse")
