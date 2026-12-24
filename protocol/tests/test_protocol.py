"""Cross-check protocol 1.1 synthetic vectors using only the standard library."""
import json
import struct
from pathlib import Path


def encode_id(subj, device, payload_type, status):
    if not (0 <= subj <= 65535 and 0 <= device <= 255 and 0 <= payload_type <= 15 and status in (0, 1)):
        raise ValueError("identifier fields")
    return subj | (device << 16) | (payload_type << 24) | (status << 28)


def encode_command(v):
    param = int(v["parameter"], 0)
    if not (0 <= v["cmd_code"] <= 255 and 0 <= v["arg_type"] <= 15 and 0 <= v["cmd_effect"] <= 15):
        raise ValueError("command fields")
    if not (0 <= v["suffix"] <= 255 and 0 <= v["cmd_param"] <= 255 and 0 <= param <= 0xFFFFFFFF):
        raise ValueError("command fields")
    return bytes([
        v["cmd_code"],
        v["arg_type"] | (v["cmd_effect"] << 4),
        v["suffix"],
        v["cmd_param"],
    ]) + struct.pack("<I", param)


def main():
    values = json.loads((Path(__file__).parent.parent / "vectors.json").read_text())
    assert values["protocol"] == {"major": 1, "minor": 1}
    for vector in values["can_identifiers"]:
        assert encode_id(vector["subj"], vector["device"], vector["type"], vector["status"]) == int(vector["id"], 16), vector["name"]
    for vector in values["item_command"]:
        assert encode_command(vector).hex() == vector["payload"], vector["name"]
    for vector in values["item_query"]:
        assert bytes([vector["suffix"]]).hex() == vector["payload"], vector["name"]
    for vector in values["capabilities"]:
        if "major" in vector:
            payload = struct.pack("<BBIBB", vector["major"], vector["minor"], int(vector["flags"], 0), 0, 0)
            assert payload.hex() == vector["payload"], vector["name"]
        else:
            assert bytes.fromhex(vector["payload"]) == b"\x00", vector["name"]
    print("PASS: semantic protocol vectors (independent Python codec)")


if __name__ == "__main__":
    main()
