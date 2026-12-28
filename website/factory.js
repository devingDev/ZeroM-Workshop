/* This checklist never touches your save. Only six marks and a display setting stay in the browser. */
"use strict";
(() => {
  const storageKey = "workshop93.factory.1";
  const get = id => document.getElementById(id);
  const items = [...document.querySelectorAll(".tick input")];
  const running = get("running");
  const links = [...document.querySelectorAll(".contents a")];
  const labels = links.map(a=>a.textContent.trim());
  let local = true;
  try {
    const saved = JSON.parse(localStorage.getItem(storageKey) || "null");
    if (Array.isArray(saved?.done)) {
      for (const box of items) box.checked = saved.done.includes(box.name);
      running.checked = saved.total === true;
    }
  } catch { local = false }
  function update() {
    const done = items.filter(box => box.checked).map(box => box.name);
    document.querySelector("progress").value = done.length;
    get("count").textContent = done.length+" of "+items.length+" steps";
    get("success").hidden = done.length !== items.length;
    document.body.classList.toggle("running",running.checked);
    for (const [i,box] of items.entries()) {
      box.closest("section").classList.toggle("checked",box.checked);
      links[i].classList.toggle("done",box.checked);
      links[i].querySelector("span").textContent = box.checked ? "✓" : i+1;
      links[i].setAttribute("aria-label",labels[i]+(box.checked?", complete":""));
    }
    try {
      if (local) localStorage.setItem(storageKey,JSON.stringify({done,total:running.checked}));
    } catch { local = false }
    get("remember").textContent = local ? "Checks stay in this browser. Untick a step to try it again." : "Checks last until you leave this page.";
  }
  for(const control of [...items,running]) control.addEventListener("change",update);
  document.querySelector(".costMode").hidden = get("progress").hidden = false;
  update();
})();
