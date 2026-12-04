"""แปลงไฟล์ CSV จาก GPS logger เป็น KML สำหรับเปิดใน Google Earth

รูปแบบ CSV: type,datetime,lat,lon,alt_m,speed_kmph,sats
  TRK = จุดเส้นทาง, WPT = หมุด waypoint
"""
import csv
import sys
from pathlib import Path
from xml.sax.saxutils import escape


def read_points(csv_path):
    track, waypoints = [], []
    with open(csv_path, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            try:
                lat = float(row["lat"])
                lon = float(row["lon"])
                alt = float(row["alt_m"])
            except (KeyError, ValueError, TypeError):
                continue  
            if lat == 0 and lon == 0:
                continue  
            point = {
                "lat": lat,
                "lon": lon,
                "alt": alt,
                "time": row.get("datetime", ""),
                "speed": row.get("speed_kmph", ""),
            }
            if row.get("type", "").strip() == "WPT":
                waypoints.append(point)
            else:
                track.append(point)
    return track, waypoints


def placemark(name, desc, p, style=""):
    style_tag = f"<styleUrl>{style}</styleUrl>" if style else ""
    return (
        "<Placemark>"
        f"<name>{escape(name)}</name>"
        f"<description>{escape(desc)}</description>"
        f"{style_tag}"
        f"<Point><coordinates>{p['lon']},{p['lat']},{p['alt']}</coordinates></Point>"
        "</Placemark>\n"
    )


def build_kml(title, track, waypoints):
    coords = " ".join(f"{p['lon']},{p['lat']},{p['alt']}" for p in track)
    parts = [
        '<?xml version="1.0" encoding="UTF-8"?>\n',
        '<kml xmlns="http://www.opengis.net/kml/2.2"><Document>\n',
        f"<name>{escape(title)}</name>\n",
        '<Style id="route"><LineStyle><color>ff0000ff</color><width>4</width></LineStyle></Style>\n',
        "<Placemark><name>Route</name><styleUrl>#route</styleUrl>"
        "<LineString><tessellate>1</tessellate>"
        f"<coordinates>{coords}</coordinates></LineString></Placemark>\n",
    ]
    if track:
        parts.append(placemark("Start", track[0]["time"], track[0]))
        parts.append(placemark("End", track[-1]["time"], track[-1]))
    for i, w in enumerate(waypoints, 1):
        parts.append(placemark(f"WPT {i}", w["time"], w))
    parts.append("</Document></kml>\n")
    return "".join(parts)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)

    src = Path(sys.argv[1])
    dst = Path(sys.argv[2]) if len(sys.argv) > 2 else src.with_suffix(".kml")

    track, waypoints = read_points(src)
    if not track:
        print("ไม่พบจุด TRK ที่ใช้ได้ในไฟล์ (เช็กว่า GPS fix แล้วหรือยัง)")
        sys.exit(1)

    dst.write_text(build_kml(src.stem, track, waypoints), encoding="utf-8")
    print(f"สำเร็จ: {len(track)} จุดเส้นทาง, {len(waypoints)} waypoint -> {dst}")


if __name__ == "__main__":
    main()