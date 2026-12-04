"""v1 부품 미리보기 그림(PNG)을 만든다. python render_previews_v1.py"""


import cadquery as cq
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import trimesh
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

import make_parts_v1 as M


def mesh_of(shape):
    s = shape.val() if isinstance(shape, cq.Workplane) else shape
    vs, ts = s.tessellate(0.05, 0.2)
    v = np.array([(p.x, p.y, p.z) for p in vs])
    return trimesh.Trimesh(v, np.array(ts), process=False)


def draw(ax, items, elev, azim, title):
    allv, tris, cols = [], [], []
    light = np.array([0.4, -0.5, 0.8])
    light /= np.linalg.norm(light)
    for mesh, color, alpha in items:
        n = mesh.face_normals
        shade = 0.45 + 0.55 * np.abs(n @ light)
        base = np.array(matplotlib.colors.to_rgb(color))
        fc = np.clip(base[None, :] * shade[:, None], 0, 1)
        tris.append(mesh.vertices[mesh.faces])
        cols.append(np.hstack([fc, np.full((len(fc), 1), alpha)]))
        if alpha > 0.5:
            allv.append(mesh.vertices)
    # 한 묶음으로 그려야 부품 사이 앞뒤 순서가 맞는다
    ax.add_collection3d(Poly3DCollection(np.vstack(tris), facecolors=np.vstack(cols), edgecolor="none"))
    v = np.vstack(allv)
    c = (v.max(0) + v.min(0)) / 2
    r = (v.max(0) - v.min(0)).max() / 2 * 0.8
    ax.set_xlim(c[0] - r, c[0] + r)
    ax.set_ylim(c[1] - r, c[1] + r)
    ax.set_zlim(c[2] - r, c[2] + r)
    ax.set_box_aspect((1, 1, 1))
    ax.view_init(elev=elev, azim=azim)
    ax.set_axis_off()
    ax.set_title(title, fontsize=10)


def main():
    vl = M.ref_shape("vl53l1x_module_ref.step")
    figs = {}
    # 조립 (25°)
    phi = 25
    items = [(mesh_of(M.sensor_bar()), "#d9d9d9", 1.0),
             (mesh_of(M.angle_holder(phi, -1)), "#f4a261", 1.0),
             (mesh_of(M.angle_holder(phi, 1)), "#f4a261", 1.0),
             (mesh_of(M.gy521_placed()), "#2a9d8f", 1.0)]
    cones = []
    for side in (-1, 0, 1):
        _, _, chip, n, _ = M.sensor_anchor(phi, side)
        items.append((mesh_of(M.place(vl, chip, n)), "#6a4c93", 1.0))
        cones.append((mesh_of(M.place(M.cone(60), chip, n)), "#e9c46a", 0.25))
    fig = plt.figure(figsize=(12, 9), dpi=110)
    draw(fig.add_subplot(2, 2, 1, projection="3d"), items + cones, 25, -60, "Assembly 25 deg (back-right: GoPro fingers)")
    draw(fig.add_subplot(2, 2, 2, projection="3d"), items + cones, 89, -90, "Assembly 25 deg (top view, front = up)")
    draw(fig.add_subplot(2, 2, 3, projection="3d"), items, 20, 120, "Assembly 25 deg (front-left: sensors)")
    draw(fig.add_subplot(2, 2, 4, projection="3d"), items, 0, 0, "Assembly (right side, front = right)")
    fig.tight_layout()
    fig.savefig(M.OUT / "preview_assembly_v1.png")
    plt.close(fig)

    fig = plt.figure(figsize=(12, 9), dpi=110)
    draw(fig.add_subplot(2, 2, 1, projection="3d"), [(mesh_of(M.angle_holder(0, 1)), "#f4a261", 1)], 35, -60, "angle_holder_R00")
    draw(fig.add_subplot(2, 2, 2, projection="3d"), [(mesh_of(M.angle_holder(30, 1)), "#f4a261", 1)], 35, -60, "angle_holder_R30")
    draw(fig.add_subplot(2, 2, 3, projection="3d"), [(mesh_of(M.angle_holder(25, 1)), "#f4a261", 1)], 89, -90, "angle_holder_R25 (top: nut slot, bolt hole)")
    mod, foam = M.vib_module_ref()
    draw(fig.add_subplot(2, 2, 4, projection="3d"),
         [(mesh_of(M.vib_holder()), "#8ecae6", 0.9), (mesh_of(mod), "#6a4c93", 1), (mesh_of(foam), "#ffb703", 1)],
         -30, -60, "vib_holder + module (from skin side)")
    fig.tight_layout()
    fig.savefig(M.OUT / "preview_holders_v1.png")
    plt.close(fig)
    print("done")


if __name__ == "__main__":
    main()
