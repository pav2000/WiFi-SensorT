/*
 * Copyright (c) 2016-2026 by Pavel Panfilov <firstlast2007@gmail.com>  telegram @pav20000
 * "WiFi Sensor" удаленный датчик температуры на базе ESP32-S3.
 * This file is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 3.0 of the License, or (at your option) any later version.
 *
 * This file is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.See the
 * GNU General Public License for more details.
 */

/** Шаблоны веб-интерфейса со встроенными стилями и сценариями браузера. */

#pragma once

/** Начало HTML, общие стили Nature, выбор темы и плотности в браузере. */
constexpr char pageStart[] = R"HTML(<!doctype html>
<html lang="ru"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" type="image/svg+xml" href="/favicon.svg">
<title>Датчик · Wi-Fi</title><style>
:root{color-scheme:light;--ink:#19241c;--muted:#566254;--line:#d6d1c3;--accent:#245934;--paper:#fffdf7;--field:#fdfbf4}
*{box-sizing:border-box}body{margin:0;background:#f7f3e8;color:var(--ink);font:1rem/1.5 system-ui,sans-serif}
[hidden]{display:none!important}
main{width:min(100% - 2rem,58rem);margin:clamp(1rem,5vw,3rem) auto}
header{margin-bottom:1.5rem}header strong{display:block;font-size:clamp(1.4rem,4vw,2rem);margin-bottom:.75rem}
nav{display:flex;gap:.3rem;border-bottom:2px solid var(--accent)}a{color:var(--accent);text-underline-offset:.2em}
nav a{border:1px solid var(--line);border-bottom:0;border-radius:.5rem .5rem 0 0;padding:.6rem clamp(.35rem,2vw,1.3rem);text-decoration:none;font-weight:650;text-align:center}
nav a[aria-current=page]{background:var(--accent);border-color:var(--accent);color:white}
section{background:var(--paper);border:1px solid var(--line);border-radius:.7rem;padding:clamp(1rem,4vw,2rem)}
h1{font-size:clamp(1.6rem,6vw,2.25rem);line-height:1.15;margin:0 0 1rem}
h2{font-size:1.2rem;margin:0 0 .75rem}
form+form{margin-top:2rem;padding-top:1.5rem;border-top:1px solid var(--line)}
p{margin:0 0 1rem;color:var(--muted)}p:last-child{margin-bottom:0}
dl{margin:0;border:1px solid var(--line);border-radius:.5rem}dl div{display:grid;grid-template-columns:minmax(5rem,1fr) 2fr;gap:.5rem;padding:.7rem .85rem}dl div+div{border-top:1px solid var(--line)}
dt{color:var(--muted)}dd{margin:0;overflow-wrap:anywhere}
.temperature-chart{margin:1.75rem 0 0}.temperature-chart canvas{display:block;width:100%;height:clamp(12rem,38vw,16rem)}
.temperature-chart figcaption{color:var(--muted);font-size:.875rem}
[role=alert]{padding:.75rem;border:1px solid #e3a8a0;border-radius:.5rem;background:#fff0eb;color:#802c24;margin-bottom:1rem}dl+[role=alert]{margin-top:1rem}
label{display:block;font-weight:600;margin:1rem 0 .25rem}
input,select,button{font:inherit;border-radius:.5rem;padding:.65rem .8rem;width:100%}
input,select{border:1px solid #a6ac9c;background:var(--field);color:var(--ink)}
fieldset{margin:1rem 0 0;padding:0;border:0;min-width:0}legend{font-weight:650}
.address-modes{display:flex;flex-wrap:wrap;gap:.45rem 1rem}.address-modes label{font-weight:400;margin:.25rem 0}
.address-modes input{width:auto}.address-fields{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,10rem),1fr));gap:0 .7rem}
button{border:0;background:var(--accent);color:white;font-weight:650;margin-top:1.2rem;cursor:pointer}
button.secondary{background:#e8ede1;color:var(--accent);margin:.5rem 0}
button:disabled{opacity:.6;cursor:default}
.field-label{font-weight:600;margin:1rem 0 .25rem}
.network-list{max-height:13rem;overflow:auto;overscroll-behavior:contain;border:1px solid var(--line);border-radius:.5rem}
.network-list button{display:block;text-align:left;overflow-wrap:anywhere;border-radius:0;margin:0;color:var(--ink);background:#fff}
.network-list button+button{border-top:1px solid var(--line)}
.network-list button[aria-pressed=true]{background:#e5eedc;color:var(--accent)}
.network-list button:focus-visible{outline-offset:-3px}
a:focus-visible,input:focus-visible,select:focus-visible,button:focus-visible{outline:2px solid #236ea7;outline-offset:3px}
@media(max-width:520px){main{width:calc(100% - 1.25rem)}nav a{flex:1;min-width:0;font-size:.9rem}section{padding:.9rem}}
@media(min-width:700px){form{max-width:42rem}form>button[type=submit]{width:auto;min-width:14rem}}
main{width:min(100% - 2rem,70rem);margin:0 auto 2rem}
header{display:flex;align-items:center;justify-content:space-between;gap:1rem;padding:1.1rem 0;margin-bottom:1.4rem;border-bottom:1px solid var(--line)}
header strong{margin:0;font-size:1.45rem;color:var(--accent)}
nav{border:0;gap:.35rem}nav a{border:0;border-radius:.55rem;color:var(--accent);padding:.55rem .9rem}
section{padding:0;border:0;background:transparent}
.tile-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:1rem;align-items:start}
.tile,.temperature-chart{min-width:0;background:var(--paper);border:1px solid var(--line);border-radius:.9rem;padding:1.2rem;box-shadow:0 2px 5px #19241c08}
.tile-grid>form{max-width:none;margin:0;padding:1.2rem;border:1px solid var(--line)}
.tile h2{color:var(--accent)}.tile button[type=submit]{width:auto;min-width:0;padding:.6rem 1rem}
.tile input[type=checkbox],.tile input[type=radio],.tile-grid>form input[type=checkbox],.tile-grid>form input[type=radio]{width:auto}
.tile-grid>form button[type=submit]{width:auto;min-width:0;padding:.6rem 1rem}
.tile-grid .address-fields{grid-template-columns:repeat(2,minmax(0,1fr))}
.tile-grid .address-fields input{min-width:0}#ntp .address-fields{align-items:end;margin-bottom:1rem}
.full-tile{grid-column:1/-1}
.temperature-pair{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:1rem}
.sensor-art{padding:.35rem;background:#e8ede1;display:grid;place-items:center;min-height:11rem}
.sensor-art svg{width:100%;max-width:19rem;height:10rem}
.temperature-value{font-size:clamp(2rem,6vw,3.5rem);line-height:1.15;font-weight:720;color:var(--accent)}
.temperature-copy{align-self:stretch;display:flex;flex-direction:column;justify-content:center}
.connection-tile{display:flex;align-items:center;justify-content:space-between;gap:.6rem 1rem;flex-wrap:wrap}
.connection-tile h2{margin:0}.online{color:var(--accent);font-weight:650}.muted{color:var(--muted)}
.temperature-chart{margin:1rem 0 0}.tile dl{border:0}.tile dl div{padding:.5rem 0}
.stats-summary{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.5rem;margin-bottom:.6rem}
.stats-summary div{background:#f7f3e8;border:1px solid var(--line);border-radius:.55rem;padding:.65rem;overflow-wrap:anywhere}
.stats-summary b{display:block;color:var(--accent);font-size:1.5rem}.stats-summary small{color:var(--muted)}
@media(max-width:620px){main{width:calc(100% - 1.25rem)}header{display:block;padding:.8rem 0;margin-bottom:1rem}header strong{margin-bottom:.6rem}nav a{flex:1;padding:.5rem .3rem}
.tile-grid{grid-template-columns:1fr;gap:.65rem}.tile,.tile-grid>form,.temperature-chart{padding:.9rem}
.temperature-pair{gap:.65rem}.sensor-art{min-height:8rem;padding:.2rem}.sensor-art svg{height:auto}
.temperature-copy{padding:.7rem}.temperature-copy h2{font-size:.95rem;margin-bottom:.3rem}.temperature-value{font-size:clamp(1.5rem,7vw,2.4rem)}}
:root{--ink:#143930;--muted:#527267;--line:#dce7e1;--accent:#08795b;--paper:#fff;--field:#fafcfb;--soft:#def5e9}
body{background:#eff4f1;font:15px/1.45 "Segoe UI",sans-serif}
main{width:min(1040px,100% - 48px)}
header,nav,header strong,.online,.item,.label,h2,.chart-top,.period,.summary{display:flex;align-items:center}
header{height:94px;padding:0;margin:0;justify-content:space-between;gap:12px}
header strong{gap:10px;font-size:21px;letter-spacing:-.7px;color:var(--ink);margin:0}
header small{background:var(--soft);border:1px solid var(--line);font-size:13px;border-radius:8px;letter-spacing:0;padding:2px 6px;color:var(--accent)}
nav a{font-size:15px;padding:10px 19px;border-radius:24px;color:var(--muted);font-weight:600}
nav a[aria-current=page]{background:var(--ink)}
.online{gap:10px;font-size:14px;color:var(--ink);font-weight:600}
.online:before{content:'';width:8px;height:8px;border-radius:50%;background:#1db77e;box-shadow:0 0 0 5px #26be811c}
.offline:before{background:#df6446;box-shadow:0 0 0 5px #df644620}
.ico{display:inline-grid;place-items:center;flex:none;width:38px;height:38px;border-radius:13px;background:var(--soft);color:#008865}
header .ico{background:var(--ink);color:white}
h2,.tile h2{color:var(--ink);gap:10px;font-weight:600;font-size:20px;letter-spacing:-.5px;margin:0 0 15px}
.tile,.tile-grid>form,.temperature-chart{min-width:0;background:#fff;border:1px solid var(--line);border-radius:24px;padding:23px 26px;box-shadow:none}
.tile-grid{align-items:stretch}
.tile-grid label,.field-label{font-size:14px;color:#46665b;font-weight:500;margin:10px 0 5px}
input,select,button{padding:9px 13px;border-radius:12px;min-height:43px}
input,select{border-color:#d5e3dc}
input:is([type=checkbox],[type=radio]){min-height:0;accent-color:var(--accent);vertical-align:middle}
button{font-size:14px;font-weight:600;margin-top:16px}
button.secondary,form[action="/network/ap"] button{color:#09694f;background:#e2f5eb}
p{font-size:14px;margin:9px 0}
summary{font-weight:600;color:var(--accent);cursor:pointer;padding:12px 0}
.stats-summary{background:#eff8f3;padding:14px 0;border-radius:15px;text-align:center;gap:0}
.stats-summary div{background:none;border:0;border-radius:0;padding:0}
.stats-summary div+div{border-left:1px solid #cfe4d9}
.stats-summary b{font-weight:600;color:var(--ink)}
.tile dl div{display:flex;justify-content:space-between;gap:10px;border-bottom:1px solid var(--line);padding:11px 0;font-size:14px}
dd{font-weight:600;text-align:right;min-width:0}
dt{color:var(--muted)}
form+.tile,form+form{margin-top:0}
#cap,#ntp{grid-column:1/-1}
#ntp .address-fields{align-items:end}
.tile-grid .address-fields{align-items:end}
.compact{display:grid;grid-template-columns:1fr auto;column-gap:12px;align-items:end}
.compact h2,.compact label{grid-column:1/-1;margin:0 0 5px}
.compact h2{margin-bottom:14px}
.compact button[type=submit]{margin:0}
.tile-grid>form:is(.display-settings,.temperature-settings){display:flex;flex-direction:column;align-items:stretch;justify-content:flex-start;gap:8px}
.tile-grid :is(.display-settings,.temperature-settings) :is(h2,label){margin:0}
.tile-grid :is(.display-settings,.temperature-settings) button[type=submit]{align-self:flex-start;margin:0}
.display-settings .send-light-setting{border-top:1px solid var(--line);margin-top:8px;padding-top:12px}
.send-light-setting small{display:block;color:var(--muted);margin:4px 0}
#ctrl-host{margin-bottom:3px}
.net #wifi-form{display:contents}
.net .tile{margin:0}
.net .current{grid-column:2;grid-row:2}
.net .current dl{display:grid;align-content:space-evenly;min-height:175px}
.net .current dl div{padding:16px 0}
.net .current progress{display:block;width:100%;margin-top:10px;accent-color:var(--accent)}
.net .current progress[hidden]{display:none}
.net form[action="/network/ap"]{grid-column:2;grid-row:1}
.net form[action="/network/ap"] p{background:#edf7f0;padding:12px 15px;border-radius:12px}
#scan-controls{display:flex;flex-direction:column;align-items:start}
#scan-controls :is(p,.field-label):empty{display:none}
#scan-controls .network-list{width:100%;margin-bottom:6px;max-height:160px}
#scan-controls .network-list button{min-height:34px;padding:5px 10px}
#scan{margin:0;min-height:40px;width:auto;flex:none;padding-inline:18px}
.net .ip fieldset{margin:0}
.tile dl div+div{border-top:0}
.switch{display:flex;align-items:center;gap:10px;justify-content:space-between}
.tile-grid>form .switch input[type=checkbox]{appearance:none;flex:none;cursor:pointer;margin:0;padding:3px;border:0;width:42px;height:24px;border-radius:20px;background:#a2b3aa}
.switch input:checked{background:#078661!important}
.switch input:before{content:'';display:block;width:18px;height:18px;border-radius:50%;background:white}
.switch input:checked:before{margin-left:auto}
.badge{font-size:12px;letter-spacing:0;border-radius:20px;background:var(--soft);color:var(--accent);padding:5px 9px;margin-left:auto}
.ctrl-pass{position:relative}
.ctrl-pass input{padding-right:42px}
.ctrl-pass button{display:flex;align-items:center;justify-content:center;position:absolute;right:2px;top:2px;margin:0;color:var(--muted);background:none;width:39px;min-height:39px;padding:0}
.net .ssidrow{display:flex;gap:8px}.ssidrow input{min-width:0}
#save-wifi{width:auto}
.modes{display:flex;gap:6px;padding:4px;background:#edf3ef;border-radius:12px}
.modes label{position:relative;text-align:center;margin:0;flex:1;padding:8px 0;cursor:pointer}
.modes label:has(:checked){background:white;border-radius:9px;color:var(--accent);box-shadow:0 1px 5px #163c2a15}
.modes input{position:absolute;opacity:0}
.modes label:focus-within{outline:2px solid #219878}
.dashboard{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:16px}
.hero{position:relative;overflow:hidden;padding:26px 34px;border-radius:24px;grid-column:1/-1;height:221px;background:var(--sky);color:var(--hero)}
.scene0{--sky:#d7efe5;--far:#99dace;--sun:#fff1ba;--m1:#83c8b7;--m2:#59b29c;--m3:#31927f;--m4:#176859;--m5:#105345;--m6:#083d36;--hero:#143930}
.scene1{--sky:#e4f3fc;--far:#b5cee9;--sun:#fffee1;--m1:#b0cce2;--m2:#86adce;--m3:#5688ac;--m4:#31668e;--m5:#245278;--m6:#163958;--hero:#153f61}
.scene2{--sky:#ffead2;--far:#f79975;--sun:#fff1ad;--m1:#eea076;--m2:#d67c61;--m3:#b55544;--m4:#983e3c;--m5:#712e34;--m6:#49212a;--hero:#642a22}
.scene3{--sky:#182549;--far:#273e76;--sun:#fff9df;--m1:#445f93;--m2:#334d81;--m3:#273c68;--m4:#192e56;--m5:#112142;--m6:#091732;--hero:#edf5ff}
.land{position:absolute;right:0;bottom:0;height:100%;width:81%}
.moon{display:none}.scene3 .moon{display:block}.scene2 .sun{transform:translateY(38px)}
.hero>div{position:relative;font-weight:600}
.label{gap:9px}.reading{font-size:92px;line-height:1.12;letter-spacing:-6px}
.reading sup{font-size:.41em;vertical-align:top;display:inline-block;margin:15px 0 0 9px;letter-spacing:-2px;font-weight:400}
.trend{margin-top:8px;font-size:14px}
.item{gap:15px;padding:21px 23px}.item div{min-width:0;overflow-wrap:anywhere}
.item b{display:block;font-weight:600;font-size:18px;margin:2px 0}.item small{display:block;color:var(--muted);font-size:14px}
.item small:last-child{font-size:13px}
.chart-top,.summary{justify-content:space-between;gap:5px}
.chart-top h2{margin:0}
.period{background:#eff4f1;border-radius:24px;padding:3px}
.period button{background:none;color:var(--muted);padding:6px 13px;margin:0;font-size:13px;min-height:0;border-radius:22px;white-space:nowrap}
.period .active{color:var(--ink);background:white;box-shadow:0 1px 4px #0001}
.temperature-chart canvas{height:175px}
.summary b{color:var(--ink);font-weight:600}
@media(max-width:780px){
main{width:calc(100% - 28px)}
header{height:auto;flex-wrap:wrap;padding:15px 2px 12px;gap:14px;margin-bottom:12px}
header strong{font-size:18px}nav{display:flex;order:3;justify-content:space-between;width:100%}nav a{flex:none;padding:8px 12px;font-size:14px}
.online{font-size:12px}.ico{width:34px;height:34px}
.dashboard,.tile-grid{display:flex;flex-direction:column;gap:10px}
.net form[action="/network/ap"]{order:2}.net .current{order:3}
.net .current dl{min-height:0}.net .current dl div{padding:10px 0}
.tile,.tile-grid>form,.temperature-chart{padding:17px;border-radius:18px}
.item{padding:12px 15px;gap:10px}.item div{display:grid;grid-template-columns:auto 1fr;flex:1;align-items:center;gap:0 6px}.item b{font-size:15px;text-align:right;margin:0}
.item small:last-child{grid-column:1/-1;font-size:12px}
h2,.tile h2{font-size:18px}
.tile-grid label,.tile dl div,button{font-size:13px}
input,select{padding:9px;font-size:14px}
.hero{height:174px;padding:19px;border-radius:18px}.land{width:100%;right:-44px}
.sun,.moon{transform-origin:605px 69px;scale:1.7 1}
.reading{font-size:clamp(48px,16vw,64px);letter-spacing:-4px}.trend{font-size:12px}
.period button{padding:5px 8px;font-size:12px}
.chart-top h2{font-size:16px}.summary{font-size:12px!important}.summary b{display:block}
}
@media(max-width:370px){.chart-top{flex-wrap:wrap}nav a{padding:7px}.compact{column-gap:5px}.tile-grid>form button[type=submit]{padding:7px 10px}.hero{padding:18px 12px}}
#ctrl-host:invalid{border:2px solid #bc2635;background:#fff2f2;outline-color:#bc2635}
:root{--bg:#eff4f1;--on:white;--nav:var(--ink)}
:root[data-theme=dark]{color-scheme:dark;--bg:#10151b;--paper:#1a212a;--field:#121922;--ink:#eef5fb;--muted:#b0c1cd;--line:#364450;--accent:#45d0cd;--soft:#203e44;--on:#102128;--nav:var(--accent)}
:root[data-theme=sand]{--bg:#f4eee0;--paper:#fffcf5;--field:#fffaf0;--ink:#42392b;--muted:#73644e;--line:#e4dac5;--accent:#255fc0;--soft:#e6edfb}
:root[data-theme=ocean]{--bg:#eaf1f8;--paper:#fff;--field:#f6faff;--ink:#0f2238;--muted:#476480;--line:#d5e3ef;--accent:#1764c1;--soft:#e1efff}
body,.stats-summary,.net form[action="/network/ap"] p,.modes,.period,.density{background:var(--bg)}
.tile,.tile-grid>form,.temperature-chart,.network-list button,.modes label:has(:checked),.period .active{background:var(--paper)}
.tile-grid label,.field-label{color:var(--muted)}
input,select,.stats-summary div+div{border-color:var(--line)}
button{color:var(--on)}
.ico,button.secondary,form[action="/network/ap"] button,.network-list button[aria-pressed=true]{color:var(--accent);background:var(--soft)}
header .ico,nav a[aria-current=page]{background:var(--nav);color:var(--on)}
.switch input:checked{background:var(--accent)!important}
.switch input:checked:before{background:var(--on)}
#ctrl-host:invalid{color:#882337}
#ntp{grid-column:auto}
.ui h2 small{font-size:13px;font-weight:400;letter-spacing:0;color:var(--muted);margin-left:auto}
.ui{font-weight:600;container-type:inline-size}
.spacing,.density{display:flex;align-items:center}
.spacing{justify-content:space-between;margin:19px 0;padding-bottom:18px;border-bottom:1px solid var(--line)}
.density{padding:4px;border-radius:13px}
.ui button{background:none;color:var(--ink);margin:0;padding:0;min-height:0}
.density button{padding:9px 14px;font-weight:400}
.density button[aria-pressed=true]{background:var(--accent);color:var(--on);font-weight:600}
.themes{display:grid;grid-template-columns:repeat(4,1fr);gap:10px;margin-top:12px}
.themes button{--base:#edf5ee;--card:white;--side:white;--a:#14785b;--l:#d9e6de}
.themes [data-theme=dark]{--base:#10151b;--card:#222d39;--side:#222d39;--a:#34c3c5;--l:#465363}
.themes [data-theme=sand]{--base:#f4eee0;--card:#fffcf5;--side:#fffcf5;--a:#2563c9;--l:#e5dfce}
.themes [data-theme=ocean]{--base:#eaf1f8;--a:#1f6fd1;--side:#0f2238;--l:#d8e6f4}
.themes i{position:relative;display:flex;gap:7%;padding:9px;height:73px;background:var(--base);border-radius:12px;margin-bottom:8px;border:1px solid #8882}
.themes i:before{content:'';width:18%;background:var(--side);border-radius:5px}
.themes i:after{content:'';flex:1;border-radius:6px;background:linear-gradient(var(--a),var(--a)) 7px 13px/40% 6px,linear-gradient(var(--l),var(--l)) 7px 25px/75% 4px,linear-gradient(var(--l),var(--l)) 7px 35px/55% 4px,var(--card);background-repeat:no-repeat}
.themes [aria-pressed=true]{position:relative;color:var(--accent)}
.themes [aria-pressed=true] i{box-shadow:inset 0 0 0 2px var(--accent)}
.themes [aria-pressed=true]:after{content:'✓';position:absolute;right:5px;top:5px;background:var(--accent);color:var(--on);border-radius:50%;width:18px;line-height:18px}
@container(max-width:365px){.themes{grid-template-columns:1fr 1fr}.ui h2,.spacing{flex-wrap:wrap;gap:8px}.ui h2 small{margin-left:0}}
@media(max-width:780px){.spacing{display:none}}
@media(min-width:781px){
:root[data-density=compact]{--gap:10px;--pad:13px 18px;--row:6px;--control:34px}
:root[data-density=cozy]{--gap:22px;--pad:27px 29px;--row:14px;--control:44px}
[data-density=cozy] main{margin-bottom:24px}
[data-density=cozy] .item{padding-block:24px}
.dashboard,.tile-grid{gap:var(--gap)}
.tile,.tile-grid>form,.temperature-chart{padding:var(--pad)}
.temperature-chart{margin-top:var(--gap)}
.tile dl div,.net .current dl div{padding-block:var(--row)}
.tile-grid :is(select,input:not([type=checkbox],[type=radio]),button[type=submit],#ntp-refresh,#scan){min-height:var(--control)}
[data-density=cozy] header{height:85px}
[data-density=cozy] .hero{height:199px;padding-block:19px}
[data-density=cozy] .temperature-chart canvas{height:158px}
[data-density=cozy] .tile-grid label:not(.modes label){margin:14px 0 6px}
[data-density=cozy] .ctrl-pass button{top:3px}
[data-density=cozy] :is(h2,.tile h2){margin-bottom:12px}
[data-density=cozy] .stats-summary{padding:11px 0}
[data-density=cozy] .tile-grid button[type=submit]{padding-block:8px}
[data-density=compact] header{height:66px}
[data-density=compact] main{margin-bottom:14px}
[data-density=compact] :is(.tile,.tile-grid>form,.temperature-chart,.hero){border-radius:17px}
[data-density=compact] .hero{height:175px;padding:15px 24px}
[data-density=compact] .reading{font-size:76px;letter-spacing:-4px}
[data-density=compact] .trend{margin-top:4px}
[data-density=compact] .item{gap:10px}
[data-density=compact] .temperature-chart canvas{height:145px}
[data-density=compact] h2{font-size:18px;margin:0 0 7px;gap:8px}
[data-density=compact] .ico{width:30px;height:30px;border-radius:10px}
[data-density=compact] .tile-grid label:not(.modes label){margin:4px 0 2px;font-size:13px}
[data-density=compact] .tile-grid :is(input:not([type=checkbox],[type=radio]),select,button[type=submit],#ntp-refresh,#scan){padding:5px var(--right-pad,11px) 5px 11px!important;border-radius:9px;font-size:14px}
[data-density=compact] .ctrl-pass{--right-pad:36px}
[data-density=compact] .ctrl-pass button{min-height:30px;width:32px}
[data-density=compact] .tile-grid button[type=submit]{margin-top:9px}
[data-density=compact] .tile-grid .compact button[type=submit]{margin:0}
[data-density=compact] .stats-summary{padding:7px 0}
[data-density=compact] summary{padding:6px 0}
[data-density=compact] .spacing{margin:7px 0 10px;padding-bottom:8px}
[data-density=compact] .density button{padding:6px 12px}
[data-density=compact] .themes{margin-top:6px}
[data-density=compact] .themes i{height:61px;margin-bottom:4px;padding:6px}
[data-density=compact] .ui{font-size:14px}
[data-density=compact] #ntp .address-fields{margin:0 0 6px}
[data-density=compact] .tile-grid p{margin:3px 0;font-size:13px}
[data-density=compact] #ntp button{margin-top:6px}
[data-density=compact] #ctrl-host{margin:0}
[data-density=compact] .tile-grid .address-fields{gap:2px 12px}
[data-density=compact] .net .current dl{min-height:130px}
[data-density=compact] .modes label{padding:5px 0}
}
</style><script>
function setAppearance(key,value,save){
  document.documentElement.dataset[key]=value;
  document.querySelectorAll('.ui button[data-'+key+']').forEach(b=>b.setAttribute('aria-pressed',String(b.dataset[key]===value)));
  if(save)try{localStorage.setItem('sensor.'+key,value)}catch{}
}
for(const [key,choices] of Object.entries({theme:['light','dark','sand','ocean'],density:['compact','cozy']})){
  let value;
  try{value=localStorage.getItem('sensor.'+key)}catch{}
  setAppearance(key,choices.includes(value)?value:choices[0]);
  document.addEventListener('DOMContentLoaded',()=>{
    document.querySelectorAll('.ui button[data-'+key+']').forEach(b=>{
      b.setAttribute('aria-pressed',String(b.dataset[key]===document.documentElement.dataset[key]));
      b.onclick=()=>setAppearance(key,b.dataset[key],true);
    });
  });
}
function icons(root) {
 const paths=["M9 14V5a3 3 0 0 1 6 0v9a5 5 0 1 1-6 0M12 9v9m-1 0h2M18 5h2m-2 4h1","M2 8q10-9 20 0M5 12q7-6 14 0m-11 4q4-4 8 0m-4 4h.01","M8 3h8v6H8zM2 15h7v6H2zM15 15h7v6h-7zM12 9v3m-7 3v-3h14v3","M12 7v5l4 2M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0","M3 4h18v13H3zM12 17v4m-5 0h10","M4 20V12M12 20V4m8 16V9","M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0M3 12h18M12 3q-8 9 0 18 8-9 0-18","M12 12h.01M8 8q-4 4 0 8m8-8q4 4 0 8M5 5q-7 7 0 14M19 5q7 7 0 14","M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0M8 12l3 3 5-6"];
 const entries=['.label,form[action="/settings/temperature"] h2','.wifi,.router h2','.controller,form[action="/settings/controller"] h2','.uptime,#ntp h2','form[action="/settings"] h2','.stats-summary','fieldset h2','form[action="/network/ap"] h2','.current h2'];
 entries.forEach((selector,i)=>root.querySelectorAll(selector).forEach(node=>{
 const target=i===5?node.previousElementSibling:node;
 const mark=document.createElement('span');
 if(i)mark.className='ico';
 mark.innerHTML='<svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="'+paths[i]+'"/></svg>';
 target.prepend(mark);
 }));
}
document.addEventListener('DOMContentLoaded',()=>icons(document));
</script></head><body><main><header><strong><span class="ico"><svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="M9 14V5a3 3 0 0 1 6 0v9a5 5 0 1 1-6 0M12 9v9m-1 0h2M18 5h2m-2 4h1"/></svg></span>WiFi Sensor <small>)HTML" SENSOR_VERSION R"HTML(</small></strong><nav aria-label="Навигация">)HTML";

/** Значок термометра в SVG для вкладки браузера. */
constexpr char faviconSvg[] = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 140 140">
<rect width="140" height="140" rx="18" fill="#17569a"/>
<g fill="none" stroke="#fff" stroke-linecap="round" stroke-linejoin="round">
<path d="M57 89V38a13 13 0 0 1 26 0v51a19 19 0 1 1-26 0Z" stroke-width="8"/>
<path d="M70 53v49" stroke-width="5"/>
</g><circle cx="70" cy="102" r="10" fill="#fff"/>
</svg>)SVG";

/** Пейзаж главной страницы с палитрой текущей сцены. */
constexpr char landscape[] = R"SVG(<svg class="land" aria-hidden="true" viewBox="0 0 850 221" preserveAspectRatio="none"><defs>
<linearGradient id="sky"><stop stop-color="var(--sky)"/><stop offset="1" stop-color="var(--far)"/></linearGradient><linearGradient id="fade"><stop stop-color="var(--sky)"/><stop offset=".48" stop-color="var(--sky)" stop-opacity="0"/></linearGradient>
<path id="pine" d="M0 4h-16l10-19h-7l10-17h-6L0-56 10-32H5l9 17H7L17 4Z"/>
<g id="grove" fill="var(--m5)"><use href="#pine" transform="translate(0 0) scale(0.28)"/><use href="#pine" transform="translate(6 -1) scale(0.65)"/><use href="#pine" transform="translate(12 -2) scale(0.55)"/><use href="#pine" transform="translate(18 -3) scale(0.45)"/><use href="#pine" transform="translate(24 -4) scale(0.35)"/><use href="#pine" transform="translate(30 -5) scale(0.72)"/><use href="#pine" transform="translate(36 -6) scale(0.62)"/><use href="#pine" transform="translate(42 -7) scale(0.52)"/><use href="#pine" transform="translate(48 -8) scale(0.42)"/><use href="#pine" transform="translate(54 -9) scale(0.32)"/></g></defs>
<rect width="850" height="221" fill="url(#sky)"/>
<circle class="sun" cx="605" cy="69" r="52" fill="var(--sun)"/>
<g class="moon"><circle cx="628" cy="51" r="47" fill="#24396b"/><path stroke="white" stroke-width="2" stroke-linecap="round" d="M438 30h1M490 57h0M421 82h0M251 35h0M310 18h0M377 43h0M315 55h0M700 71h1M760 23h0M731 50h0M560 15h0M802 62h0M821 18h0"/></g>
<path fill="var(--m1)" d="M0 180L355 65 474 128 533 92 650 135 750 71 850 110V221H0"/>
<path fill="var(--m2)" d="M0 201L280 123 410 166 546 111 646 164 850 92V221H0"/>
<path fill="var(--m3)" d="M0 230Q290 80 554 186Q704 132 850 149V230"/>
<path fill="var(--m4)" d="M240 221Q495 194 625 175T850 119V230"/>
<use href="#grove" transform="translate(374 220) scale(.8 0.36)"/><use href="#grove" transform="translate(420 211) scale(.8 0.45999999999999996)"/><use href="#grove" transform="translate(466 202) scale(.8 0.56)"/><use href="#grove" transform="translate(512 193) scale(.8 0.66)"/><use href="#grove" transform="translate(558 184) scale(.8 0.76)"/><use href="#grove" transform="translate(604 175) scale(.8 0.86)"/><use href="#grove" transform="translate(650 166) scale(.8 0.9600000000000001)"/><use href="#grove" transform="translate(696 157) scale(.8 1.06)"/><use href="#grove" transform="translate(742 148) scale(.8 1.1600000000000001)"/><use href="#grove" transform="translate(788 139) scale(.8 1.26)"/><use href="#grove" transform="translate(834 130) scale(.8 1.3599999999999999)"/>
<path fill="var(--m5)" d="M350 224L850 125V225"/><path fill="var(--m6)" d="M490 225Q700 213 850 153V225"/><rect width="850" height="221" fill="url(#fade)"/></svg>)SVG";

/** Форма станции Wi-Fi с поиском сетей, ручным вводом и настройками IPv4. */
constexpr char wifiForm[] = R"HTML(<form action="/wifi" method="post" id="wifi-form">
<div class="tile router"><h2>Подключение к Wi-Fi</h2>
<input type="hidden" name="token" value="%FORM_TOKEN%">
<div id="scan-controls" hidden>
<label for="ssid" id="network-label">Имя сети · выбор или ручной ввод</label>
<div id="networks" class="network-list" role="group" aria-labelledby="network-label" hidden></div>

<p id="scan-status" role="status" aria-live="polite"></p>
</div>
<div class="ssidrow"><input id="ssid" name="ssid" value="%STA_SSID%" required maxlength="32" autocomplete="off" autocapitalize="none" spellcheck="false"><button id="scan" class="secondary" type="button">Поиск</button></div>
<label for="password">Пароль</label><div class="ctrl-pass">
<input id="password" name="password" type="password" maxlength="64" autocomplete="new-password">
<button id="password-toggle" type="button" aria-controls="password" aria-label="Показать пароль" aria-pressed="false" hidden><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" aria-hidden="true"><path d="M2 12Q12-4 22 12Q12 28 2 12M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0"/></svg></button></div>
%KEEP_PASSWORD%</div>
<div class="tile ip"><fieldset><h2>Параметры IPv4</h2><div class="modes">
<label><input id="dhcp-mode" type="radio" name="mode" value="dhcp" %DHCP%> DHCP</label>
<label><input id="static-mode" type="radio" name="mode" value="static" %STATIC%> Статический IPv4</label>
</div><div id="static-fields" class="address-fields">
<div><label for="address">IPv4-адрес</label><input id="address" name="address" maxlength="15" inputmode="decimal" value="%ADDRESS%"></div>
<div><label for="mask">Маска</label><input id="mask" name="mask" maxlength="15" inputmode="decimal" value="%MASK%"></div>
<div><label for="gateway">Шлюз</label><input id="gateway" name="gateway" maxlength="15" inputmode="decimal" value="%GATEWAY%"></div>
<div><label for="dns">DNS</label><input id="dns" name="dns" maxlength="15" inputmode="decimal" value="%DNS%"></div>
</div></fieldset>
<p>После смены сети подтвердите новый IP через домашнюю сеть за 120 с. Иначе вернутся прежние настройки.</p>
<button type="submit" id="save-wifi">Сохранить и подключиться</button></div></form>
<script>
const networks = document.getElementById('networks');
const scan = document.getElementById('scan');
const status = document.getElementById('scan-status');
const ssid = document.getElementById('ssid');
const save = document.getElementById('save-wifi');
const password = document.getElementById('password');
const passwordToggle = document.getElementById('password-toggle');
const staticMode = document.getElementById('static-mode');
const staticFields = document.getElementById('static-fields');
function updateAddressMode() {
  staticFields.hidden = !staticMode.checked;
  for (const field of staticFields.querySelectorAll('input')) {
    field.required = staticMode.checked;
    field.disabled = !staticMode.checked;
  }
}
staticMode.addEventListener('change', updateAddressMode);
document.getElementById('dhcp-mode').addEventListener('change', updateAddressMode);
updateAddressMode();
passwordToggle.hidden = false;
passwordToggle.addEventListener('click', () => {
  const reveal = password.type === 'password';
  password.type = reveal ? 'text' : 'password';
  passwordToggle.setAttribute('aria-pressed', String(reveal));
});
document.getElementById('scan-controls').hidden = false;
function markSelected() {
  for (const button of networks.querySelectorAll('button[data-ssid]')) {
    button.setAttribute('aria-pressed', button.dataset.ssid === ssid.value);
  }
}
networks.addEventListener('click', (event) => {
  const button = event.target.closest('button[data-ssid]');
  if (!button) return;
  ssid.value = button.dataset.ssid;
  markSelected();
  networks.hidden=true;
});
ssid.addEventListener('input', markSelected);
async function scanWifi() {
  scan.disabled = true;
  save.disabled = true;
  networks.hidden = true;
  status.textContent = 'Ищем сети…';
  try {
    const token = document.querySelector('#wifi-form [name=token]').value;
    const started = await fetch('/wifi/scan', {method:'POST', cache:'no-store', body:new URLSearchParams({token})});
    if (!started.ok) throw new Error();
    for (let attempt = 0; attempt < 20; attempt++) {
      await new Promise(resolve => setTimeout(resolve, 750));
      const result = await fetch('/wifi/scan', {cache:'no-store'});
      if (result.status === 202) continue;
      if (!result.ok) throw new Error();
      networks.innerHTML = await result.text();
      networks.hidden = !networks.firstElementChild;
      markSelected();
      status.textContent = networks.hidden ? 'Сети не найдены. Можно ввести имя вручную.' : '';
      return;
    }
    throw new Error();
  } catch {
    status.textContent = 'Не удалось получить список. Можно ввести имя вручную.';
  } finally {
    scan.disabled = false;
    save.disabled = false;
  }
}
scan.addEventListener('click', scanWifi);
ssid.addEventListener('focus',()=>{if(networks.firstElementChild) networks.hidden=false;else if(!scan.disabled)scanWifi();});
// Populate the list on demand so the two network cards stay compact.
</script>)HTML";

/** Форма изменения имени открытой точки настройки. */
constexpr char apForm[] = R"HTML(<form action="/network/ap" method="post">
<h2>Точка доступа датчика</h2>
<p>Открытая · 192.168.4.1. Удержание BOOT включает и выключает точку. Тайм-аут 5 минут без действий, максимум 15 минут.</p>
<input type="hidden" name="token" value="%FORM_TOKEN%">
<label for="ap-ssid">Имя точки</label><input id="ap-ssid" name="ap_ssid" value="%AP_SSID%" required maxlength="32" autocomplete="off" autocapitalize="none" spellcheck="false">
<button type="submit">Сохранить имя точки</button></form>)HTML";

/** Параметры SNTP, ручная синхронизация и настройки оформления браузера. */
constexpr char ntpForm[] = R"HTML(<form id="ntp" action="/settings/ntp" method="post" class="full-tile">
<h2>NTP-сервер</h2>
<input type="hidden" name="token" value="%FORM_TOKEN%">
<label class="switch">Включить синхронизацию<input type="checkbox" name="ntp_enabled" value="1" %NTP_ENABLED%></label>
<div class="address-fields">
<div><label for="ntp-host">Адрес сервера</label>
<input id="ntp-host" name="ntp_host" value="%NTP_HOST%" maxlength="127" autocapitalize="none" spellcheck="false" required></div>
<div><label for="ntp-hours">Смещение UTC, ч</label>
<input id="ntp-hours" name="ntp_hours" type="number" step="1" min="-12" max="14" value="%NTP_HOURS%" required></div></div>
<p>После подключения к Wi-Fi и каждые 6 часов.</p>
<p id="ntp-result" aria-live="polite">%NTP_STATUS%</p>
<div style="display:flex;gap:.6rem;flex-wrap:wrap">
<button type="submit" style="margin:0">Сохранить</button>
<button type="button" class="secondary" style="width:auto;margin:0;padding:.6rem 1rem" id="ntp-refresh" %NTP_DISABLED%>Обновить</button></div>
</form>
<article class="tile ui">
<h2><span class="ico"><svg width="21" height="21" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7"><rect x="3" y="3" width="18" height="18" rx="3"/><path d="M3 9H21M10 9V21"/></svg></span>Интерфейс<small>Только в этом браузере</small></h2>
<div class="spacing">Плотность<div class="density" role="group" aria-label="Плотность">
<button type="button" data-density="compact">Компактная</button>
<button type="button" data-density="cozy">Просторная</button></div></div>
Цветовая схема
<div class="themes" role="group" aria-label="Цветовая схема">
<button type="button" data-theme="light"><i></i>Светлая</button>
<button type="button" data-theme="dark"><i></i>Графит</button>
<button type="button" data-theme="sand"><i></i>Песок</button>
<button type="button" data-theme="ocean"><i></i>Океан</button>
</div></article>
</div>
<script>
(() => {
  const form = document.getElementById('ntp');
  const button = document.getElementById('ntp-refresh');
  const result = document.getElementById('ntp-result');
  button.onclick = async () => {
    if (Array.from(form.elements).some(e => e.type === 'checkbox' ?
        e.checked !== e.defaultChecked : e.tagName === 'INPUT' && e.value !== e.defaultValue)) {
      result.textContent = 'Сначала сохраните изменения NTP.';
      return;
    }
    button.disabled = true;
    result.textContent = 'Запрос времени…';
    try {
      let response = await fetch('/settings/ntp/refresh', {
        method:'POST', body:new URLSearchParams({token:form.elements.token.value})
      });
      for (let i=0; response.status === 202 && i<15; i++) {
        await new Promise(resolve => setTimeout(resolve,1000));
        response = await fetch('/settings/ntp/status',{cache:'no-store'});
      }
      if (response.status === 202) result.textContent = 'Сервер пока не ответил. Повторные запросы продолжатся автоматически.';
      else if (response.ok || response.status === 409) result.textContent = await response.text();
      else result.textContent = 'Обновите страницу и повторите запрос.';
    } catch { result.textContent = 'Нет связи с датчиком.'; }
    finally { button.disabled = false; }
  };
})();
</script>)HTML";
/** Формы таймера дисплея, усреднения и передачи показаний на контроллер. */
constexpr char deviceForm[] = R"HTML(<div class="tile-grid"><form class="compact display-settings" action="/settings" method="post">
<h2>Дисплей</h2><input type="hidden" name="token" value="%FORM_TOKEN%">
<label for="screen-timeout">Отключение подсветки</label>
<select id="screen-timeout" name="screen_timeout">%SCREEN_OPTIONS%</select>
<input type="hidden" name="send_light_present" value="1">
<div class="send-light-setting">
<label class="switch">Индикация передачи<input type="checkbox" name="send_light" value="1" %SEND_LIGHT_CHECKED%></label>
<small>Зелёная вспышка при успехе, красная при ошибке</small></div>
<button type="submit">Сохранить</button></form>
<form class="compact temperature-settings" action="/settings/temperature" method="post"><h2>Датчик температуры <span class="badge">DS18B20</span></h2>
<input type="hidden" name="token" value="%FORM_TOKEN%">
<label for="average-samples">Усреднение · замер каждые 5 с</label>
<select id="average-samples" name="average_samples">%AVERAGE_OPTIONS%</select>

<button type="submit">Сохранить</button></form>
<form action="/settings/controller" method="post"><h2>Передача на контроллер</h2>
<input type="hidden" name="token" value="%CTRL_TOKEN%">
<label class="switch">Включить передачу<input type="checkbox" name="enabled" value="1" %CTRL_ENABLED%></label>
<div class="address-fields">
<div><label for="ctrl-host">IP или имя</label>
<input id="ctrl-host" data-saved="%HAS_SECRET%" name="host" maxlength="63" value="%CTRL_HOST%" placeholder="Введите IP-адрес"></div>
<div><label for="ctrl-port">Порт</label><input id="ctrl-port" name="port" type="number" min="1" max="65535" required value="%CTRL_PORT%"></div>
<div><label for="ctrl-id">Номер датчика</label>
<input id="ctrl-id" name="sensor_id" type="number" min="1" max="65535" required value="%CTRL_ID%"></div>
<div><label for="ctrl-interval">Интервал, с</label>
<input id="ctrl-interval" name="interval" type="number" min="5" max="3600" required value="%CTRL_INTERVAL%"></div>
<div><label for="ctrl-login">Логин</label>
<input id="ctrl-login" name="login" maxlength="32" value="%CTRL_LOGIN%" autocomplete="username"></div>
<div><label for="ctrl-password">Пароль</label>
<div class="ctrl-pass"><input id="ctrl-password" name="password" type="password" maxlength="64" autocomplete="new-password" placeholder="Без изменений">
<button type="button" aria-label="Показать пароль" aria-pressed="false" onclick="const field=this.previousElementSibling;field.type=field.type==='password'?'text':'password';this.setAttribute('aria-pressed',field.type==='text')"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8"><path d="M2 12Q12-4 22 12Q12 28 2 12M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0"/></svg></button></div></div></div>
<script>
(()=>{
  const host=document.getElementById('ctrl-host');
  const form=host.form;
  const fields=['host','port','login'].map(name=>form.elements.namedItem(name));
  const password=document.getElementById('ctrl-password');
  const original=fields.map(field=>field.defaultValue);
  function checkRecipient(){
    const changed=fields.some((field,i)=>field.value!==original[i]);
    password.required=changed && host.dataset.saved==='1' && !form.elements.clear_password.checked;
    password.placeholder=password.required?'Введите заново':'Без изменений';
  }
  form.addEventListener('input',checkRecipient);
  window.addEventListener('pageshow',checkRecipient);
  const enabled=host.form.elements.namedItem('enabled');
  function validateHost(){
    host.required=enabled.checked;
    const missing=enabled.checked && !host.value.trim();
    host.setCustomValidity(missing?'Введите IP-адрес или имя контроллера':'');
    host.setAttribute('aria-invalid',String(missing));
  }
  enabled.addEventListener('change',validateHost);
  host.addEventListener('input',validateHost);
  window.addEventListener('pageshow',validateHost);
  validateHost();
})();
</script>
<label><input type="checkbox" name="clear_password" value="1"> Удалить сохранённый пароль</label>
<button type="submit">Сохранить</button></form>)HTML";

/** Обновление карточек состояния без перезагрузки всей страницы. */
constexpr char statusRefresh[] = R"HTML(<script>
(() => {
  const root=document.getElementById('status-details');
  const label=document.querySelector('header .online');
  const reading=root.querySelector('.reading');
  const trend=root.querySelector('.trend');
  let last=Date.now();
  function freshness(){
    const age=Math.floor((Date.now()-last)/1000);
    if(age<15)return;
    label.textContent=age>=30?'Нет связи с датчиком':'Нет обновления';
    label.classList.add('offline');
    reading.style.opacity='.5';
    trend.textContent='Последние данные '+age+' с назад';
    root.querySelector('.uptime small:last-child').textContent='Данные устарели';
  }
  function card(name,value,note){
    const tile=root.querySelector('.'+name);
    tile.querySelector('b').textContent=value;
    tile.querySelector('small:last-child').textContent=note;
  }
  async function refresh(){
    const controller=new AbortController();
    const timeout=setTimeout(()=>controller.abort(),4500);
    try {
      const response=await fetch('/api/status',{cache:'no-store',signal:controller.signal});
      if(!response.ok)return;
      const d=await response.json();
      if(!Array.isArray(d.alerts)||typeof d.temperature!=='string')return;
      root.querySelector('.hero').className='hero scene'+d.scene;
      reading.firstChild.nodeValue=d.temperature;
      trend.textContent=d.trend;
      card('wifi',d.wifi,d.address);
      card('controller',d.controller,d.response);
      card('uptime',d.uptime,d.summary);
      root.querySelectorAll('[role=alert]').forEach(node=>node.remove());
      for(const message of d.alerts){
        const p=document.createElement('p');
        p.className='full-tile';
        p.setAttribute('role','alert');
        p.textContent=message;
        root.append(p);
      }
      last=Date.now();
      reading.style.opacity='';
      label.textContent=d.online?'В сети':'Нет сети';
      label.classList.toggle('offline',!d.online);
    } catch { freshness(); }
    finally { clearTimeout(timeout);setTimeout(refresh,5000); }
  }
  setInterval(freshness,1000);
  setTimeout(refresh,5000);
})();
</script>)HTML";

/** График истории температуры с выбором периода и расчётом сводных значений. */
constexpr char temperatureChart[] = R"HTML(<figure class="temperature-chart">
<div class="chart-top"><h2>Температура</h2><div class="period"><button value="1800">30 мин</button><button value="3600">1 ч</button><button class="active" value="7200">2 ч</button></div></div>
<canvas id="temperature-plot" role="img" aria-label="График температуры DS18B20"></canvas>
<figcaption class="summary" id="temperature-caption">Загрузка истории…</figcaption>
</figure><script>
(() => {
  const canvas = document.getElementById('temperature-plot');
  const caption = document.getElementById('temperature-caption');
  let windowSeconds=7200;
  document.querySelectorAll('.period button').forEach(button=>button.onclick=()=>{
    windowSeconds=Number(button.value);
    document.querySelector('.period .active').classList.remove('active');
    button.classList.add('active');
    draw();
  });
  let history;

  function draw() {
    if (!history) return;
    const width = canvas.clientWidth;
    const height = canvas.clientHeight;
    if (width < 90 || height < 80) return;
    const density = Math.min(window.devicePixelRatio || 1, 2);
    canvas.width = Math.round(width * density);
    canvas.height = Math.round(height * density);
    const ctx = canvas.getContext('2d');
    ctx.scale(density, density);
    const points=history.points.filter(p=>history.now-p[0]<=windowSeconds);
    if(!points.length){caption.textContent='Нет измерений за этот период';return;}
    const values = points.map(point => point[1]);
    const min = Math.min(...values);
    const max = Math.max(...values);
    const average=values.reduce((a,b)=>a+b,0)/values.length;
    caption.innerHTML=[['Минимум',min],['Средняя',average],['Максимум',max]].map(([label,v])=>'<span>'+label+' <b>'+v.toFixed(1).replace('.',',')+' °C</b></span>').join('');
    const tick=Math.max(.2,Math.ceil((max-min)*2.5)/10);
    const low = Math.floor(min / tick) * tick - tick;
    const high = Math.ceil(max / tick) * tick + tick;
    const left = 38, right = width - 10, top = 19, bottom = height - 27;
    const oldest = history.now - windowSeconds;
    const x = t => left + (t - oldest) / windowSeconds * (right - left);
    const y = t => bottom - (t - low) / (high - low) * (bottom - top);
    ctx.font = '12px system-ui, sans-serif';
    const color=name=>getComputedStyle(canvas).getPropertyValue('--'+name).trim();
    const accent=color('accent');
    ctx.fillStyle = color('muted');
    ctx.strokeStyle = color('line');
    ctx.fillText('°C', 0, 12);
    for (let value = low; value <= high; value += tick) {
      const lineY = y(value);
      ctx.beginPath();
      ctx.moveTo(left, lineY);
      ctx.lineTo(right, lineY);
      ctx.stroke();
      ctx.textAlign = 'right';
      ctx.fillText(value.toFixed(1).replace('.',','), left - 6, lineY + 4);
    }
    const divisions = width < 410 ? 2 : 4;
    const ages = Array.from({length: divisions + 1}, (_, i) => windowSeconds / 60 * (1 - i / divisions));
    ages.forEach((age, index) => {
      const lineX = x(history.now - age * 60);
      ctx.beginPath();
      ctx.moveTo(lineX, top);
      ctx.lineTo(lineX, bottom);
      ctx.stroke();
      ctx.textAlign = index === 0 ? 'left' : age === 0 ? 'right' : 'center';
      const m=(history.minute+1440-age)%1440;
      const label=history.minute>=0 ? [Math.floor(m/60),m%60].map(t=>String(t).padStart(2,'0')).join(':') : age ? '−'+age+' мин':'сейчас';
      ctx.fillText(label,lineX,height-7);
    });
    ctx.strokeStyle = accent;
    ctx.fillStyle = accent;
    const area=ctx.createLinearGradient(0,top,0,bottom);
    area.addColorStop(0,accent+'40');area.addColorStop(1,accent+'00');
    ctx.fillStyle=area;
    for(let i=1;i<points.length;i++){
      const [a,b]=points[i-1],[c,d]=points[i];
      if(c-a>history.intervalSeconds*1.5)continue;
      ctx.beginPath();ctx.moveTo(x(a),bottom);ctx.lineTo(x(a),y(b));ctx.lineTo(x(c),y(d));ctx.lineTo(x(c),bottom);ctx.fill();
    }
    ctx.fillStyle=accent;
    ctx.lineWidth = 2;
    ctx.lineJoin = 'round';
    ctx.beginPath();
    points.forEach(([time, value], i) => {
      if (i && time - points[i - 1][0] <= history.intervalSeconds * 1.5) ctx.lineTo(x(time), y(value));
      else ctx.moveTo(x(time), y(value));
    });
    ctx.stroke();
    for (const [time, value] of points) {
      ctx.beginPath();
      ctx.arc(x(time), y(value), points.length < 20 ? 2.5 : 1.5, 0, 2 * Math.PI);
      ctx.fill();
    }
  }

  async function load() {
    try {
      const response = await fetch('/temperature-history', {cache:'no-store'});
      if (!response.ok) throw new Error();
      history = await response.json();
      draw();
    } catch {
      caption.textContent = 'Не удалось обновить историю.';
    } finally {
      setTimeout(load, 10000);
    }
  }
  window.addEventListener('resize', draw);
  load();
})();
</script>)HTML";

/** Закрывающая часть всех HTML-страниц. */
constexpr char networkSpeedTestControls[] = R"HTML(
<button type="button" class="secondary" id="network-speed-test">Измерить скорость загрузки</button>
<label class="switch">Отключить энергосбережение Wi-Fi на время замера<input type="checkbox" id="network-speed-no-sleep" checked></label>
<progress id="network-speed-progress" aria-label="Загрузка тестовых данных" value="0" max="1048576" hidden></progress>
<p id="network-speed-result" role="status" hidden></p>
<script>
(() => {
  const button = document.getElementById('network-speed-test');
  const noSleep = document.getElementById('network-speed-no-sleep');
  const result = document.getElementById('network-speed-result');
  const progress = document.getElementById('network-speed-progress');
  const expectedBytes = progress.max;
  const format = (value, digits) => value.toLocaleString('ru-RU', {maximumFractionDigits: digits});

  button.addEventListener('click', async () => {
    button.disabled = true;
    noSleep.disabled = true;
    progress.value = 0;
    progress.hidden = false;
    result.hidden = false;
    result.textContent = 'Загружаем 1 МиБ…';
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 65000);
    try {
      const start = performance.now();
      const url = '/api/network/speedtest' + (noSleep.checked ? '' : '?power_save=keep');
      const response = await fetch(url, {cache: 'no-store', signal: controller.signal});
      if (response.status === 409) {
        result.textContent = 'Другой замер уже выполняется.';
        return;
      }
      if (!response.ok || !response.body) throw new Error();

      const reader = response.body.getReader();
      let bytes = 0;
      let first, last;
      while (true) {
        const {done, value} = await reader.read();
        if (done) break;
        if (!value.byteLength) continue;
        last = performance.now();
        if (bytes === 0) first = last;
        bytes += value.byteLength;
        if (bytes > expectedBytes) throw new Error();
        progress.value = bytes;
      }
      if (bytes !== expectedBytes) throw new Error();

      const duration = last - start;
      const speed = bytes * 8 / (Math.max(1, duration) * 1000);
      result.textContent = format(speed, 2) + ' Мбит/с за всю загрузку · задержка до первых данных ' +
        format(first - start, 1) + ' мс';
    } catch (error) {
      result.textContent = error.name === 'AbortError'
        ? 'Время замера истекло.'
        : 'Не удалось загрузить тестовые данные.';
    } finally {
      clearTimeout(timeout);
      controller.abort();
      progress.hidden = true;
      noSleep.disabled = false;
      button.disabled = false;
    }
  });
})();
</script>
)HTML";

constexpr char pageEnd[] = "</section></main></body></html>";
