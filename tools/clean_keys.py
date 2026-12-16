"""Removes keys that are switched off from online/config.json. Run `git pull` first, then commit and push."""
import json

path = "online/config.json"
with open(path, encoding="utf8") as f:
    config = json.load(f)
config["keys"] = [k for k in config["keys"] if k["enabled"]]
with open(path, "w", encoding="utf8", newline="\n") as f:
    json.dump(config, f, indent=2)
    f.write("\n")
