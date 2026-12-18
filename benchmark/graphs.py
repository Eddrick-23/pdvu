# /// script
# requires-python = ">=3.12"
# dependencies = [
#     "pandas",
#     "matplotlib"
# ]
# ///

import pandas as pd
from matplotlib import pyplot as plt
from pathlib import Path
from json_parser import print_memory_summary


data_dir = Path(__file__).resolve().parent / "output" / "csv"

print("################################ text pdf data(Physical Footprint) ################################")
data_pdvu = pd.read_csv(data_dir / "pdvu_footprint_auto_bench_text_heavy.csv")
data_tdf = pd.read_csv(data_dir / "tdf_footprint_auto_bench_text_heavy.csv")

print_memory_summary(data_pdvu.to_dict("records"), "pdvu")
print_memory_summary(data_tdf.to_dict("records"), "tdf")

plt.figure(figsize=(10, 5), dpi=120)
plt.plot(data_pdvu['time'], data_pdvu['physical_footprint_mib'],linestyle='-', color='blue', label="pdvu")
plt.plot(data_tdf['time'], data_tdf['physical_footprint_mib'],linestyle='-', color='red', label="tdf")
plt.xlabel("Time since baseline start (s)")
plt.ylabel("Physical footprint (MiB)")
plt.title("Auto Test Memory Usage Benchmark(Text Heavy)")
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.show()

print("################################ image heavy pdf data(Physical Footprint) ################################")
data_pdvu = pd.read_csv(data_dir / "pdvu_footprint_auto_bench_img_heavy.csv")
data_tdf = pd.read_csv(data_dir / "tdf_footprint_auto_bench_img_heavy.csv")

print_memory_summary(data_pdvu.to_dict("records"), "pdvu")
print_memory_summary(data_tdf.to_dict("records"), "tdf")

plt.figure(figsize=(10, 5), dpi=120)
plt.plot(data_pdvu['time'], data_pdvu['physical_footprint_mib'],linestyle='-', color='blue', label="pdvu")
plt.plot(data_tdf['time'], data_tdf['physical_footprint_mib'],linestyle='-', color='red', label="tdf")
plt.xlabel("Time since baseline start (s)")
plt.ylabel("Physical footprint (MiB)")
plt.title("Auto Test Memory Usage Benchmark(Image Heavy)")
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.show()
