"""Run in Blender with the provided AC2_Ezio.blend open. Output is a local mod asset."""
import collections
import pathlib
import struct
import sys

import bpy
import numpy as np


def channel(name):
    for side, prefix in enumerate(("Left", "Right")):
        if not name.startswith(prefix):
            continue
        part = name[len(prefix):]
        joints = ["Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot"]
        joints += [f"Hand{digit}{joint}" for digit in ("Thumb","Index","Middle","Ring","Pinky") for joint in (1,2,3)]
        if part in joints:
            return 1 + side * 21 + joints.index(part)
    return None


pieces = collections.defaultdict(list)
for obj in bpy.context.visible_objects:
    if obj.type != "MESH" or any(s in obj.name for s in ("Hood", "Cape", "Pouch", "Knives")):
        continue
    arm = obj.find_armature()
    mesh = obj.data
    mesh.calc_loop_triangles()
    uv = mesh.uv_layers.active.data
    points = []
    for v in mesh.vertices:
        pos = obj.matrix_world @ v.co
        weights = collections.Counter()
        for group in v.groups:
            bone = arm.data.bones.get(obj.vertex_groups[group.group].name) if arm else None
            slot = None
            while bone and slot is None:
                slot = channel(bone.name)
                bone = bone.parent
            weights[slot or 0] += group.weight
        top = weights.most_common(4) or [(0,1)]
        total = sum(w for _, w in top)
        ids = [i for i,w in top]
        vals = [round(w/total*255) for i,w in top]
        vals[0] += 255-sum(vals)
        points.append((pos[:],(ids+[0]*4)[:4],(vals+[0]*4)[:4]))
    for tri in mesh.loop_triangles:
        # The chest and skirt objects also contain the face, eyes and collar.
        # The first-person camera sits inside those surfaces.
        if any(points[i][0][2] > 1.50 and abs(points[i][0][0]) < .19 for i in tri.vertices):
            continue
        material = obj.material_slots[tri.material_index].material
        images = [n.image for n in material.node_tree.nodes if n.type=="TEX_IMAGE" and n.image]
        image = next((im for im in images if "diffuse" in im.name.lower()),images[0] if images else None)
        masked = any(link.to_socket.name == "Alpha" and link.to_node.type == "BSDF_PRINCIPLED" for link in material.node_tree.links)
        for idx in tri.loops:
            p, ids, weights = points[mesh.loops[idx].vertex_index]
            u,v = uv[idx].uv
            pieces[image,masked].append(struct.pack("<5f8B",*p,u,v,*ids,*weights))

dst = pathlib.Path(sys.argv[sys.argv.index("--")+1])
dst.parent.mkdir(parents=True,exist_ok=True)
with dst.open("wb") as f:
    f.write(struct.pack("<4sI",b"EZM1",len(pieces)))
    for (image,masked), verts in pieces.items():
        if image:
            w,h = image.size
            px = np.empty(w*h*4,dtype=np.float32)
            image.pixels.foreach_get(px)
            rgb = px.reshape(h,w,4)[:,:,:3].clip(0,1)
            srgb = np.where(rgb<=.0031308,rgb*12.92,1.055*rgb**(1/2.4)-.055)
            color = np.full((h,w,4),255,dtype=np.uint8)
            color[:,:,:3] = np.rint(255*srgb[:,:,::-1])
            if masked:
                color[:,:,3] = np.rint(255*px.reshape(h,w,4)[:,:,3].clip(0,1))
        else:
            w=h=1
            color=np.full((1,1,4),255,dtype=np.uint8)
        f.write(struct.pack("<III",w,h,len(verts)))
        f.write(color.tobytes())
        f.write(b"".join(verts))
print("Exported",sum(map(len,pieces.values()))//3,"triangles to",dst)
