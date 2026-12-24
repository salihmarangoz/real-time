"""Fetch the Overture Maps themes the city needs into parquet files (anonymous S3, bbox filter)."""
import duckdb, os, sys, time

REL = "2026-12-16.0"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../work/city/overture")
os.makedirs(OUT, exist_ok=True)
S3 = f"s3://overturemaps-us-west-2/release/{REL}"
#            west   south  east   north
NEAR = (28.700, 40.900, 29.260, 41.200)   # buildings
WIDE = (28.300, 40.600, 29.700, 41.450)   # coast, water, land use

con = duckdb.connect()
con.execute("INSTALL httpfs; LOAD httpfs; INSTALL spatial; LOAD spatial; SET s3_region='us-west-2'; SET threads=12;")

def fetch(name, theme, typ, box, cols="*", where="true"):
    f = f"{OUT}/{name}.parquet"
    if os.path.exists(f):
        return
    t = time.time()
    w, s, e, n = box
    con.execute(f"""COPY (SELECT {cols} FROM read_parquet('{S3}/theme={theme}/type={typ}/*', hive_partitioning=0)
        WHERE bbox.xmax >= {w} AND bbox.xmin <= {e} AND bbox.ymax >= {s} AND bbox.ymin <= {n} AND {where})
        TO '{f}.tmp' (FORMAT PARQUET, COMPRESSION ZSTD)""")
    os.rename(f + ".tmp", f)
    k = con.execute(f"SELECT count(*) FROM '{f}'").fetchone()[0]
    print(f"{name}: {k} rows, {os.path.getsize(f)/1e6:.1f} MB, {time.time()-t:.0f} s", flush=True)

fetch("building", "buildings", "building", NEAR)
fetch("water", "base", "water", WIDE)
fetch("land", "base", "land", WIDE)
fetch("land_use", "base", "land_use", WIDE)
fetch("land_cover", "base", "land_cover", WIDE)
