/* This file and all player resources work from the same directory. */
"use strict";
(() => {
  const toggle = document.querySelector(".menu-button");
  function show(open) {
    toggle.setAttribute("aria-expanded",String(open));
    toggle.querySelector("span").textContent = open ? "−" : "+";
  }
  toggle.hidden = false;
  toggle.addEventListener("click", () => show(toggle.getAttribute("aria-expanded") !== "true"));
  document.getElementById("menus").addEventListener("click", e => {
    if (e.target.closest("a")) show(false);
  });
  document.querySelector("nav").addEventListener("keydown", e => {
    if (e.key === "Escape" && toggle.getAttribute("aria-expanded") === "true") {
      show(false);
      toggle.focus();
    }
  });
  function disclosureFor(section) {
    return section instanceof HTMLDetailsElement ? section : null;
  }
  function expandSection() {
    const section = document.getElementById(location.hash.slice(1));
    const disclosure = disclosureFor(section);
    if (!disclosure) return;
    disclosure.open = true;
    section.scrollIntoView({block:"start"});
  }
  window.addEventListener("hashchange", expandSection);
  window.addEventListener("load", expandSection, {once:true});
  // A second visit to the same fragment does not fire hashchange.
  document.querySelectorAll('a[href^="#"]').forEach(link => {
    const target = disclosureFor(document.getElementById(link.hash.slice(1)));
    if (target) link.addEventListener("click", () => {
      target.open = true;
    });
  });
})();
(() => {
  const film = document.getElementById("film");
  const frame = document.getElementById("screen");
  const play = document.getElementById("begin");
  const error = document.getElementById("video-error");
  const jumps = [...document.querySelectorAll("a[data-jump]")];
  const topics = [...document.querySelectorAll("#topics a")];
  const byKey = new Map(topics.map(a => [a.dataset.jump, a]));
  let current = null;
  let cue = null;
  if (!film.canPlayType("video/mp4")) {
    error.hidden = false;
    return;
  }
  // file:// pages get opaque origins. Local VTT tracks otherwise fail in Chromium.
  if (location.protocol === "file:" && window.Blob && URL.createObjectURL) {
    const inlineTracks = {"captions": "WEBVTT\n\n1\n00:00:00.150 --> 00:00:02.714\nOne tap of the wand lays three planks.\n\n2\n00:00:02.770 --> 00:00:03.874\nWant them back?\n\n3\n00:00:03.930 --> 00:00:07.105\nCrouch, tap the sky,\nand there's your undo button.\n\n4\n00:00:07.190 --> 00:00:09.144\nWorkshop 93 adds five mods\n\n5\n00:00:09.200 --> 00:00:11.730\nto Minecraft on the PlayStation Vita.\n\n6\n00:00:11.800 --> 00:00:15.025\nYou can earn powered flight,\nall in Survival.\n\n7\n00:00:15.147 --> 00:00:18.652\nFor your first build,\npress Square, then Triangle.\n\n8\n00:00:18.807 --> 00:00:22.330\nPick an idea and jump\nstraight to the recipe.\n\n9\n00:00:23.167 --> 00:00:26.042\nThe journal has 28 goals to guide you.\n\n10\n00:00:27.227 --> 00:00:28.421\nHere's a shortcut.\n\n11\n00:00:28.477 --> 00:00:31.037\nUse that same wand\nto finish a Coke Oven.\n\n12\n00:00:31.657 --> 00:00:34.291\nBake coal into coke, add iron ingots,\n\n13\n00:00:34.347 --> 00:00:36.833\nand you've got steel for\nyour first machines.\n\n14\n00:00:38.657 --> 00:00:40.787\nSee that one block of iron ore?\n\n15\n00:00:41.987 --> 00:00:45.188\nThe Enrichment Chamber turns\nit into two piles of dust.\n\n16\n00:00:45.507 --> 00:00:48.104\nSmelt those, and you've\ndoubled your iron.\n\n17\n00:00:48.160 --> 00:00:51.107\nLet's automate it.\nThere's gold in this chest.\n\n18\n00:00:51.790 --> 00:00:53.734\nSet the pipe to Pull from that side,\n\n19\n00:00:53.790 --> 00:00:56.070\nand the chamber gets to work on its own.\n\n20\n00:00:57.920 --> 00:00:59.915\nTwo chests, one Grid.\n\n21\n00:01:00.200 --> 00:01:02.154\nAnd within eight blocks\nof the Controller,\n\n22\n00:01:02.210 --> 00:01:04.917\nQuick Craft can use\nthe supplies you've put away.\n\n23\n00:01:06.687 --> 00:01:08.045\nFancy a change of pace?\n\n24\n00:01:08.527 --> 00:01:10.121\nKitchen adds 16 crops,\n\n25\n00:01:10.177 --> 00:01:13.046\nfour fruit trees and 41 recipes.\n\n26\n00:01:13.287 --> 00:01:15.977\nTwo tomatoes and a clove\nof garlic make the sauce.\n\n27\n00:01:16.033 --> 00:01:18.629\nAdd dough and cheese,\nand bake it on the stove.\n\n28\n00:01:18.907 --> 00:01:21.627\nThere's your pizza. Four slices.\n\n29\n00:01:23.013 --> 00:01:26.543\nAt the Tool Forge, try an Ember\nSteel head on an iron handle.\n\n30\n00:01:27.653 --> 00:01:29.387\nThe head smelts what you mine,\n\n31\n00:01:29.443 --> 00:01:31.709\nand the handle brings\nit straight to you.\n\n32\n00:01:33.073 --> 00:01:34.693\nNow hold Down as you mine.\n\n33\n00:01:35.038 --> 00:01:37.027\nSix gold ingots in one go.\n\n34\n00:01:37.083 --> 00:01:39.808\nHold Select and tap L to find Extras.\n\n35\n00:01:40.113 --> 00:01:41.307\nTurn on the minimap,\n\n36\n00:01:41.363 --> 00:01:44.071\nor hold Left or Right\nto bring up the item wheel.\n\n37\n00:01:46.017 --> 00:01:48.950\nTo fly in Survival,\nyou'll need two kinds of core.\n\n38\n00:01:49.157 --> 00:01:51.450\nThe first comes from your reactor.\n\n39\n00:01:51.937 --> 00:01:54.191\nFeed nuclear waste into a Waste Barrel,\n\n40\n00:01:54.247 --> 00:01:56.551\nand you get a Decay Core every minute.\n\n41\n00:01:58.090 --> 00:02:00.538\nFor a Star Core, we're heading to Mars.\n\n42\n00:02:01.095 --> 00:02:02.549\nFirst stop, the Moon.\n\n43\n00:02:03.140 --> 00:02:05.522\nMine eight Titanium for a heat shield.\n\n44\n00:02:06.050 --> 00:02:08.174\nAnd right there, that's Cheese Ore.\n\n45\n00:02:09.070 --> 00:02:10.810\nTake four slices for the trip.\n\n46\n00:02:12.710 --> 00:02:15.845\nFollow the blue beam and use\nfour Ember at the altar.\n\n47\n00:02:16.920 --> 00:02:19.890\nThe Mars Warden always\ndrops a Star Core.\n\n48\n00:02:20.303 --> 00:02:22.804\nUse those cores to build\nyour flight unit.\n\n49\n00:02:22.860 --> 00:02:24.354\nCharge it on an Energy Cube.\n\n50\n00:02:24.410 --> 00:02:26.969\nPut on the full MekaSuit\nand double-tap Jump.\n\n51\n00:02:29.673 --> 00:02:30.860\nReady to try it?\n\n52\n00:02:31.121 --> 00:02:33.339\nThree cobblestone and two sticks.\n\n53\n00:02:33.663 --> 00:02:35.233\nThat's your first wand.\n\n", "chapters": "WEBVTT\n\n00:00:00.000 --> 00:00:15.567\nWorkshop 93 in Survival\n\n00:00:15.567 --> 00:00:27.167\nIdeas and the journal\n\n00:00:27.167 --> 00:00:48.050\nSteel and machines\n\n00:00:48.050 --> 00:01:06.667\nPipez and connected storage\n\n00:01:06.667 --> 00:01:22.833\nKitchen crops and cooking\n\n00:01:22.833 --> 00:01:32.983\nTool Forge\n\n00:01:32.983 --> 00:01:45.967\nExtras and shortcuts\n\n00:01:45.967 --> 00:01:57.950\nFission and Decay Cores\n\n00:01:57.950 --> 00:02:20.383\nBeyond the Moon and Mars\n\n00:02:20.383 --> 00:02:37.800\nMekaSuit flight\n\n"};
    for (const track of film.querySelectorAll("track")) {
      track.src = URL.createObjectURL(new Blob([inlineTracks[track.kind]], {type:"text/vtt"}));
    }
  }
  function showControls() {
    play.hidden = true;
    film.controls = true;
  }
  function markActive() {
    const t = cue === null ? film.currentTime : cue;
    let active = topics[0];
    for (const a of topics) {
      if (Number(a.dataset.time) <= t + 0.001) active = a;
    }
    if (active === current) return;
    if (current) current.removeAttribute("aria-current");
    current = active;
    current.setAttribute("aria-current", "time");
  }
  function seek() {
    if (cue !== null && film.readyState >= 1) {
      const t = cue;
      cue = null;
      film.currentTime = t === 0 ? 0 : t + .001;
      markActive();
    }
  }
  function start() {
    showControls();
    const p = film.play();
    if (p) p.catch(e => {
      if (!["AbortError", "NotAllowedError"].includes(e.name)) error.hidden = false;
    });
  }
  function visit(key, autoPlay) {
    const anchor = byKey.get(key);
    if (!anchor) return;
    showControls();
    cue = Number(anchor.dataset.time);
    markActive();
    if (!film.readyState) {
      film.preload = "auto";
      if (film.networkState === 0) film.load();
    } else seek();
    // Only start playback from an explicit click. Opening a shared timestamp is silent.
    if (autoPlay) start();
    else film.pause();
    const rect = frame.getBoundingClientRect();
    if (rect.top < 0 || rect.bottom > innerHeight || !autoPlay) {
      frame.scrollIntoView({block:"start", behavior:"instant"});
    }
  }
  film.addEventListener("loadedmetadata", seek);
  film.addEventListener("play", showControls);
  film.addEventListener("timeupdate", markActive);
  film.addEventListener("seeked", markActive);
  film.addEventListener("error", () => { error.hidden = false; showControls(); });
  film.querySelector("source").addEventListener("error", () => { error.hidden = false; showControls(); });
  play.addEventListener("click", () => { start(); film.focus({preventScroll:true}); });
  for (const a of jumps) {
    a.addEventListener("click", event => {
      if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey || event.button) return;
      if (!byKey.has(a.dataset.jump) || film.error) return;
      event.preventDefault();
      visit(a.dataset.jump, true);
      try {
        history.replaceState(null, "", "#" + a.dataset.jump);
      } catch (_) { /* Some standalone viewers do not permit replacing the file URL. */ }
      if (!a.closest("#topics") || a.getBoundingClientRect().top > innerHeight) {
        film.focus({preventScroll:true});
      }
    });
  }
  function followLink() {
    const key = location.hash.slice(1);
    if (key === "watch") frame.scrollIntoView({block:"start"});
    if (byKey.has(key)) visit(key,false);
  }
  film.controls = false;
  play.hidden = false;
  markActive();
  window.addEventListener("hashchange", followLink);
  followLink();
})();

(() => {
  const shots = JSON.parse(document.getElementById("gallery-data").textContent);
  const pic = document.getElementById("shot");
  let index = 0;
  function show(at) {
    index = (at + shots.length) % shots.length;
    const [name, title, words] = shots[index];
    const path = "images/" + name + ".png";
    pic.src = path;
    pic.alt = title + ". " + words;
    document.getElementById("caption").textContent = words;
    document.getElementById("counter").textContent =
      String(index+1).padStart(2,"0") + " / " + String(shots.length).padStart(2,"0");
    for (const id of ["zoom","enlarge"]) document.getElementById(id).href = path;
  }
  document.getElementById("prev").addEventListener("click", () => show(index-1));
  document.getElementById("next").addEventListener("click", () => show(index+1));
  document.querySelector(".gallery-control").hidden = false;
})();

// Keep the full food grid and handbook link when native dialogs aren't supported.
(() => {
  const modal = document.getElementById("recipe");
  if (!modal || !modal.showModal) return;
  const body = document.getElementById("dish-body");
  const close = document.getElementById("dish-close");
  const back = document.getElementById("dish-back");
  const data = JSON.parse(document.getElementById("food-data").textContent);
  const art = new Map();
  const history = [];
  let current;
  function make(tag, text, cls) {
    const node = document.createElement(tag);
    if (text) node.textContent = text;
    if (cls) node.className = cls;
    return node;
  }
  function pick(key) {
    if (key === current) return;
    const previous = history.indexOf(key);
    if (previous >= 0) history.length = previous;
    else if (current) history.push(current);
    display(key);
  }
  function list(title, entries) {
    if (!entries.length) return;
    const ul = make("ul", null, "ingredients");
    for (const [count, name, key] of entries) {
      const li = make("li");
      const node = make(key ? "button" : "span");
      if (key) {
        node.type = "button";
        node.dataset.to = key;
        node.append(art.get(key).cloneNode());
        node.addEventListener("click", () => pick(key));
      }
      node.append((count ? count + " × " : "") + name);
      li.append(node);
      ul.append(li);
    }
    body.append(make("h4", title), ul);
  }
  function display(key) {
    current = key;
    back.hidden = !history.length;
    const item = data[key];
    const head = make("div", null, "head");
    const text = make("div");
    const heading = make("h3", item.name);
    heading.id = "dish-name";
    heading.tabIndex = -1;
    const batch = item.batch ? " · Makes " + item.batch : "";
    text.append(make("p", item.how + batch, "where"), heading);
    head.append(art.get(key).cloneNode(), text);
    body.replaceChildren(head);
    list("Ingredients",item.parts);
    if (item.food) {
      const unit = item.unit || (item.batch > 1 ? " each" : "");
      const value = item.food + (item.food === 1 ? " drumstick" : " drumsticks") + unit;
      body.append(make("p",value + (item.power ? " · "+item.power : ""),"effect"));
    }
    body.append(make("p",item.tip,"tip"));
    list("Used in", item.used.map(id => [0,data[id].name,id]));
    if (!modal.open) modal.showModal();
    modal.scrollTop = 0;
    heading.focus({preventScroll:true});
  }
  for (const tile of document.querySelectorAll(".collection [data-food]")) {
    const key = tile.dataset.food;
    art.set(key,tile.querySelector("img"));
    const open = make("button");
    open.type = "button";
    open.setAttribute("aria-haspopup","dialog");
    open.append(...tile.childNodes);
    tile.append(open);
    tile.className = "linked";
    open.addEventListener("click", () => {
      // Remember the tile even on browsers where tapping doesn't focus buttons.
      open.focus({preventScroll:true});
      history.length = 0;
      display(key);
    });
  }
  document.querySelector(".pantry-guide").hidden = false;
  back.addEventListener("click", () => {
    if (history.length) display(history.pop());
  });
  close.addEventListener("click", () => modal.close());
  modal.addEventListener("click", event => {
    if (event.target !== modal) return;
    const r = modal.getBoundingClientRect();
    if (event.clientX < r.left || event.clientX > r.right || event.clientY < r.top || event.clientY > r.bottom) modal.close();
  });
})();

// The question and its answer use two frames from the same pipe on the same save.
(() => {
  const panel = document.getElementById("choices");
  const photo = document.getElementById("puzzle");
  const zoom = document.getElementById("pipeZoom");
  const supply = document.getElementById("supply");
  const receive = document.getElementById("receive");
  const again = document.getElementById("again");
  const verdict = document.getElementById("verdict");
  const initial = {src:photo.getAttribute("src"),alt:photo.alt};
  panel.hidden = false;
  function showResult(done, words) {
    zoom.href = photo.src = done ? "images/lessons/pipe-pull.png" : initial.src;
    photo.alt = done ? "The chest now says Pull. The yellow arrow goes from the chest into the pipe. The blue arrow goes from the pipe into the machine." : initial.alt;
    verdict.textContent = words;
    verdict.classList.toggle("correct", done);
    supply.hidden = receive.hidden = done;
    again.hidden = !done;
  }
  supply.addEventListener("click", () => {
    showResult(true, "Yes! Switch the chest from Push to Pull. The yellow arrow now leads out of the chest. Follow it through the pipe to the blue arrow going into the machine.");
    again.focus({preventScroll:true});
  });
  receive.addEventListener("click", () => {
    showResult(false, "The machine is already set to receive the gold. Take a look at the other arrow. Which way would the ore need to leave the chest?");
  });
  again.addEventListener("click", () => {
    showResult(false, "");
    supply.focus({preventScroll:true});
  });
})();
