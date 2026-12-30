#!/usr/bin/env python3
"""Offline geographic evidence from engine samples, not a rendered-game screenshot."""
import csv
import math
import os
import re
from pathlib import Path
os.environ.setdefault('MPLCONFIGDIR','/tmp/ovirix-matplotlib')
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource
import numpy as np

root=Path(__file__).resolve().parents[1];e=root/'docs/reports/evidence/phase-06'
version=re.search(r'GENERATOR (\d+)',(e/'survey-999.log').read_text())[1]
fig,axes=plt.subplots(1,3,figsize=(15,5),constrained_layout=True)
for ax,seed in zip(axes,(999,424242,20261229)):
    rows=list(csv.DictReader((e/f'survey-{seed}.csv').open()))
    h=np.array([int(row['height']) for row in rows]).reshape(129,129)
    rgb=LightSource(azdeg=315,altdeg=45).shade(h,cmap=plt.get_cmap('terrain'),vert_exag=1,dx=128,dy=128,blend_mode='soft')
    ax.imshow(rgb,origin='lower',extent=(-8.192,8.192,-8.192,8.192));ax.set_title(f'Seed {seed} · altitude {h.min()}–{h.max()} m')
    ax.set_xlabel('X (km)');ax.set_ylabel('Z (km)')
fig.suptitle(f'Ovirix · générateur v{version} · relevés CPU 128 m · 16,384 km par côté\nCarte technique, sans eau ni image de paysage importée')
fig.savefig(e/'geographic-surveys.svg');plt.close(fig)
route=[]
with (e/'mountain-traverse-999.csv').open() as file:
    for row in csv.reader(file):route.append(tuple(map(float,row[:3])))
d=[0.]
for a,b in zip(route,route[1:]):d.append(d[-1]+math.hypot(a[0]-b[0],a[2]-b[2]))
fig,(ax,bx)=plt.subplots(1,2,figsize=(12,4),constrained_layout=True)
ax.plot([p[0] for p in route],[p[2] for p in route],color='#626f37');ax.set_aspect('equal');ax.set_xlabel('X (m)');ax.set_ylabel('Z (m)');ax.set_title('Parcours continu, seed 999')
bx.fill_between(d,[p[1]-1 for p in route],0,color='#788753');bx.set_xlabel('Distance horizontale du chemin (m)');bx.set_ylabel('Altitude du sol (m)');bx.set_ylim(0,650);bx.grid(alpha=.2);bx.set_title('Montée de 428 m, puis descente de 476 m')
fig.suptitle('Profil du terrain déterministe · voxels 1 m · chemin de qualification CPU')
fig.savefig(e/'mountain-route-profile.svg');plt.close(fig)
print('Geographic survey and physical route figures exported; these are CPU data plots, not phone screenshots.')

# Technical catalogue of the exact original PNG references, without changing
# the game assets. The C++ exporter already flips OpenGL rows for PNG display.
names=['grass_top','grass_side','dirt','humus','clay','sand','gravel','granite',
       'limestone','slate','basalt','snow_top','snow_side','ice','stone',
       'wood_side','wood_end','leaves']
fig,axes=plt.subplots(6,3,figsize=(15,12),constrained_layout=True)
for ax,name in zip(axes.flat,names):
    pixels=np.concatenate([plt.imread(root/'art/textures/natural'/f'{name}_v{i}.png') for i in range(1,4)],axis=1)
    ax.imshow(pixels,interpolation='nearest')
    ax.set_title(name+' · 3 variantes 32×32',fontsize=10)
    ax.set_xticks([]);ax.set_yticks([])
    for x in (31.5,63.5):ax.axvline(x,color='#ddd',linewidth=.6)
fig.suptitle('Ovirix · catalogue original du moteur · 54 textures RGBA 32×32\nVisualisation technique des PNG canoniques ; faces latérales dans leur orientation en jeu',fontsize=13)
fig.savefig(e/'texture-catalogue.png',dpi=100);plt.close(fig)
