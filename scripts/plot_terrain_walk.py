#!/usr/bin/env python3
"""Standalone benchmark figures from a completed phase-6 device walk."""
import argparse
from datetime import datetime
import json
import os
import re
os.environ.setdefault('MPLCONFIGDIR','/tmp/ovirix-matplotlib')
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from device_support import ROOT
p=argparse.ArgumentParser(description=__doc__);p.add_argument('label');p.add_argument('--interrupted',action='store_true');a=p.parse_args()
e=ROOT/'docs/reports/evidence/phase-06';data=json.loads((e/(a.label+('-observations.json' if a.interrupted else '.json'))).read_text())
lines=(e/(a.label+'-live.log')).read_text().splitlines()
def stamp(line):return datetime.strptime('2026-'+line[:18],'%Y-%m-%d %H:%M:%S.%f').timestamp()
begin=next(line for line in lines if 'QUALIFICATION exploration begin;' in line)
pid=begin.split()[2];start=next(stamp(line) for line in lines if 'World: generator=' in line and line.split()[2]==pid)
perf=[];height=[];pauses=[];pause=None
for line in lines:
    if len(line)<18 or not line[:2].isdigit() or line.split()[2]!=pid:continue
    t=(stamp(line)-start)/60
    if 'Perf:' in line:perf.append((t,{k:float(v) for k,v in re.findall(r'(\w+)=([\d.]+)',line)}))
    m=re.search(r'Player: pos=[-.\d]+,([-.\d]+),',line)
    if m:height.append((t,float(m[1])))
    if 'QUALIFICATION checkpoint pause begin;' in line:pause=t
    if 'QUALIFICATION checkpoint pause end;' in line:pauses.append((pause,t))
fig,axes=plt.subplots(4,1,figsize=(12,11),sharex=True,constrained_layout=True)
def plot_metric(ax,key,label,color):
    values=[(t,v[key]) for t,v in perf if key in v];ax.plot([t for t,v in values],[v for t,v in values],label=label,color=color,linewidth=.9)
plot_metric(axes[0],'fps','FPS par fenêtre ≈1 s','#337c6b');axes[0].axhline(30,color='#b76b35',linestyle='--',label='Objectif 30 FPS');axes[0].set_ylim(0,65);axes[0].set_ylabel('FPS');axes[0].legend(loc='lower left')
axes[1].plot([t for t,y in height],[y for t,y in height],color='#677d40');axes[1].set_ylabel('Pieds du joueur (m)')
plot_metric(axes[2],'render_ms','Soumission CPU + construction mesurée','#4a78a4');plot_metric(axes[2],'gpu_ms','Intervalle GPU asynchrone valide','#9a6f49');plot_metric(axes[2],'swap_ms','eglSwapBuffers (CPU)','#719c91');axes[2].set_ylabel('ms échantillonnées');axes[2].legend(loc='upper left')
times=[];pss=[];gl=[];native=[];skin=[];battery=[];gpu=[];status=[]
for index,s in enumerate(data['memory_thermal_samples']):
    times.append(s['elapsed_s']/60)
    # The target can exit between the final telemetry read and dumpsys. Keep
    # that observation missing rather than inventing a zero-memory sample.
    pss.append(s['pss_kib']/1024 if s['pss_kib'] is not None else float('nan'))
    memory=(e/f'{a.label}-memory-{index:03d}.log').read_text()
    def mem(name):
        match=re.search(r'^\s*'+re.escape(name)+r'\s+(\d+)',memory,re.M);return int(match[1])/1024 if match else float('nan')
    gl.append(mem('GL mtrack'));native.append(mem('Native Heap'))
    raw=(e/f'{a.label}-thermal-{index:03d}.log').read_text()
    hal=raw.split('Current temperatures from HAL:',1)[1].split('Current cooling devices',1)[0]
    temps={name:float(value) for value,name in re.findall(r'Temperature\{mValue=([\d.]+), mType=[^,]+, mName=([^,]+)',hal)}
    skin.append(temps.get('VIRTUAL-SKIN',float('nan')));battery.append(temps.get('battery',float('nan')));gpu.append(temps.get('G3D',float('nan')));status.append(s['thermal_status'])
axes[3].plot(times,pss,label='PSS Android',color='#4a78a4');axes[3].plot(times,gl,label='GL mtrack Android',color='#8f6c9d');axes[3].plot(times,native,label='Heap natif PSS',color='#a78d45')
payload=[(t,v['gpu_bytes']/1048576) for t,v in perf];axes[3].plot([t for t,v in payload],[v for t,v in payload],label='Buffers/textures possédés (estimation)',color='#719c91');axes[3].set_ylabel('Mio');axes[3].legend(loc='upper left')
idle_start=(stamp(begin)-start)/60
for ax in axes:
    ax.axvspan(0,idle_start,color='#dddddd',alpha=.4)
    for x,y in pauses:ax.axvspan(x,y,color='#dddddd',alpha=.4)
    ax.grid(alpha=.2)
axes[-1].set_xlabel('Minutes depuis le lancement (préchauffage et pause en gris)')
fig.suptitle('Ovirix phase 6 · '+a.label+' · Pixel 6 Pro · 3120×1440\n'+('ESSAI INTERROMPU — qualification complète non acquise' if a.interrupted else 'Mesures de l’essai terminé ; périodes inactives séparées'))
fig.savefig(e/(a.label+'-performance.svg'));plt.close(fig)
fig,(ax,bx)=plt.subplots(2,1,figsize=(12,6),sharex=True,constrained_layout=True)
ax.plot(times,skin,label='VIRTUAL-SKIN (HAL actuel)',color='#a36d40');ax.plot(times,battery,label='Batterie (HAL actuel)',color='#647d9d');ax.plot(times,gpu,label='G3D (HAL actuel)',color='#8c799b');ax.set_ylabel('°C rapportés');ax.legend();ax.grid(alpha=.2)
bx.step(times,status,where='post',color='#667e47');bx.set_yticks(range(7));bx.set_ylim(-.2,6.2);bx.set_ylabel('État thermique Android');bx.set_xlabel('Minutes depuis le lancement');bx.grid(alpha=.2)
fig.suptitle('Thermique · '+a.label+' · valeurs actuelles HAL, pas les anciennes valeurs en cache')
fig.savefig(e/(a.label+'-thermal.svg'));plt.close(fig)
print('Standalone performance and thermal SVG exported.')
