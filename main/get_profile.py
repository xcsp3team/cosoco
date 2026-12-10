import os
import re
import sys

r = sys.argv[1]
rootdir = "/tmp/results-cosoco-traces"

for root, dirs, files in os.walk(rootdir):
    start = False
    if r in root:
        with open(f"{root}/execution.out", "r") as f:
            for line in f:
                if "Bench" in line:
                    print(line)
                if "c  ----------------------" in line:
                    print("\n\n\n\n")
                    break
                if start and "c " in line:
                    print(line[0:-1])
                if "Profiling" in line:
                    start = True
