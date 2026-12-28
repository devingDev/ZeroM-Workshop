/* The same player runs on the site and from the extracted download. No accounts or tracking. */
"use strict";
(() => {
  const library = window.WORKSHOP_FILMS;
  if (!library) return;
  const { media, shelves, icons } = library;
  const node = id => document.getElementById(id);
  // A previous tour used this filename with the opposite console prompts.
  const movieURL = m => !library.local && m===media.overview ? m.src+"?v=93x1" : m.src;
  const film = node("film");
  if (!film.canPlayType("video/mp4")) return;
  const names = { factory:"Your First Factory", moon:"From Wheat to the Moon", shorts:"Shorts", tour:"Gameplay tour" };
  const path = (group, item) => group + "/" + item.id;
  const pages = Object.entries(shelves).flatMap(([group, chapters]) =>
    chapters.map((item, index) => ({group, item, index, url:path(group,item)})));
  const byURL = new Map(pages.map(page => [page.url,page]));
  const first = group => pages.find(page => page.group === group);
  const reader = node("words");
  const list = node("list");
  const input = node("lookup");
  const pace = node("pacing");
  const time = t => Math.floor((t+.001)/60)+":"+String(Math.floor(t+.001)%60).padStart(2,"0");
  const letter = n => String(n).padStart(2, "0");
  const countLabel = () => isShort()?letter(current.index+1)+" / "+letter(inMovie().length):inMovie().length+" chapters";
  function sectionName(group,index) {
    if (group==="shorts" || group==="tour") return letter(index+1);
    return index===0?"Opening":letter(index);
  }
  const clock = str => str.split(":").reduce((seconds,n) => seconds*60+Number(n),0);
  const elm = (tag, text) => {
    const n=document.createElement(tag);
    if (text !== undefined) n.textContent=text;
    return n;
  };
  const mark = (el,on) => on ? el.setAttribute("aria-current","true") : el.removeAttribute("aria-current");
  const normal = query => query.toLowerCase().replace(/[-_.,?/]/g," ").replace(/\s+/g," ").trim();
  const linkTo = url => { const a=elm("a"); a.href="#"+url; a.dataset.to=url; return a; };
  const isShort = () => current.group === "shorts";
  const inMovie = () => shelves[current.group];
  let current, activeFilm, blob, pending, stopOn, lines=[], selectedWord, selectedStep;
  let clockID, generation=0, ready=false, takingSeek=false, browseUntil=0, closedAtEnd=false;

  function details(text) {
    node("feedback").textContent=text;
    node("feedback").hidden=!text;
  }

  function setHash(url,how) {
    if (!how || location.hash==="#"+url) return;
    try {
      history[how+"State"](null,"","#"+url);
    } catch (error) {
      // Some local-file browsers don't support pushState. Playback still works.
    }
  }

  function reveal(container, target, center=false) {
    if (!target || container.clientHeight===0) return;
    const rect=target.getBoundingClientRect(), box=container.getBoundingClientRect();
    if (center || rect.bottom>box.bottom || rect.top<box.top) {
      container.scrollTop+=rect.top-box.top-(container.clientHeight-rect.height)*.4;
    }
  }

  function highlight(force=false) {
    for(const a of list.querySelectorAll("a")) mark(a,a.dataset.to===current.url);
    if (!input.value && (force || (performance.now()>browseUntil && !list.contains(document.activeElement)))) {
      reveal(list,list.querySelector("a[aria-current]"),force);
    }
  }

  function buildList() {
    const query=normal(input.value);
    const numbers=query.split(" ").filter(Boolean);
    let shown=pages.filter(page=>page.group===current.group);
    if (query) {
      shown=pages.map(page=>{
        const {item,group}=page;
        const lead=normal(item.title+" "+item.tags+" "+names[group]);
        const all=lead+" "+normal(item.steps.map(s=>s[1]).join(" ")+" "+item.check);
        const score=numbers.every(k=>all.includes(k))
          ? (normal(item.title).includes(query)?12:0)+numbers.filter(k=>lead.includes(k)).length+1 : 0;
        return {page,score};
      }).filter(r=>r.score).sort((a,b)=>b.score-a.score).map(r=>r.page);
    }
    node("indexName").textContent=query?"All videos":isShort()?"One job at a time":"Chapters";
    node("count").textContent=query?shown.length+" found":countLabel();
    node("clear").hidden=!input.value;
    node("none").hidden=!!shown.length;
    list.hidden=!shown.length;
    list.replaceChildren();
    for(const page of shown) {
      const row=elm("li"), a=linkTo(page.url), {item,group}=page;
      if(item.ad) {
        const label=elm("span","Ad");
        label.className="ad";
        a.append(label);
      } else {
        const img=elm("img");
        img.alt="";img.width=29;img.height=29;img.src=icons[item.icon];a.append(img);
      }
      const title=elm("span");
      if (query) title.append(elm("small",names[group]));
      title.append(document.createTextNode(item.title));
      a.append(title,elm("time",time(group==="shorts"?Math.round(item.end):item.start)));
      row.append(a);
      list.append(row);
    }
    list.scrollTop=0;
    highlight(true);
  }

  function notes(page) {
    const {item,group,index}=page;
    for(const tab of node("collections").querySelectorAll("a")) mark(tab,tab.dataset.pick===group);
    node("position").textContent=names[group]+"  /  "+sectionName(group,index);
    node("jobTitle").textContent=item.title;
    document.title=item.title+" • Workshop 93 on PS Vita";
    node("tipTitle").textContent=item.ad?"Game break":group==="tour"?"When you play":"Good to know";
    node("check").textContent=item.check;
    const more=node("more");
    let route=item.more;
    let moreText="See it in the full guide →";
    if (group==="factory" && item.id==="moon") {route="moon/launch"; moreText="Make Rocket Fuel →"}
    if (group==="factory" && item.id==="flight") {route="moon"; moreText="Watch the second guide →"}
    if (group==="moon" && item.id==="route") {route="moon/launch"; moreText="Skip to the Rocket →"}
    if (group==="moon" && item.id==="menu") {route="factory"; moreText="Start with the early machines →"}
    if (group==="tour") {
      route=["factory","factory/wand","factory/steel","factory/pipe","moon/kitchen","moon/tools","factory/extras","moon/layers","moon/launch","moon/unit"][index];
    }
    if (!route && group==="factory") {
      const related=pages.find(p=>p.group==="shorts"&&p.item.more===page.url);
      if (related) {route=related.url;moreText="Try the short lesson →"}
    }
    if (item.ad) {
      more.href="https://store.steampowered.com/app/4922110/Felzi/";
      more.textContent="Find Felzi on Steam ↗";
      delete more.dataset.to;
    } else if (route) {
      more.href="#"+route;
      more.textContent=moreText;
      more.dataset.to=route;
    }
    more.hidden=!item.ad&&!route;
    const reference=node("reference");
    reference.hidden=!item.read;
    if(item.read){
      reference.href=item.read[0];
      reference.textContent=item.read[1]+" ↗";
    }
    const stage = {
      oven: "oven", steel: "power", power:"power", circuit:"chamber", rf:"chamber",
      tools:"chest", pipe:"chest", side:"smelt", store:"grid"
    };
    const [branch,topic]=(item.more || page.url).split("/");
    const build=node("buildList");
    build.hidden=branch!=="factory" || !(topic==="tour" || stage[topic]);
    build.href="factory.html"+(stage[topic]?"#"+stage[topic]:"");
    selectedStep=null;
    const steps=node("steps");
    steps.replaceChildren();
    for (const [at,text,id] of item.steps) {
      const li=elm("li"),a=linkTo(page.url+"/"+id);
      a.append(elm("time",time(at)),elm("span",text));
      li.append(a);steps.append(li);
    }
    node("control").hidden=isShort();
    const replay=isShort()?"short":"chapter";
    node("again").replaceChildren("Replay ",elm("span",replay));
    node("again").setAttribute("aria-label","Replay "+replay);
    node("next").disabled=index===inMovie().length-1;
    node("next").setAttribute("aria-label",isShort()?"Next short":"Next chapter");
    if (!input.value) node("count").textContent=countLabel();
  }

  function captions(m) {
    node("readTitle").textContent=m.name;
    lines=[];
    selectedWord=null;
    reader.replaceChildren();
    for(const cue of m.vtt.trim().replace(/\r/g,"").split(/\n\n+/)) {
      const parts=cue.split("\n");
      const at=parts.findIndex(x=>x.includes(" --> "));
      if (at<0) continue;
      const [begin,end]=parts[at].split(" --> ").map(clock);
      const button=elm("button");button.type="button";button.dataset.cue=begin;
      const text=parts.slice(at+1).join(" ").replaceAll("&amp;","&");
      button.append(elm("time",time(begin)),elm("span",text));
      reader.append(button);
      lines.push({begin,end,button});
    }
    const show=[...film.textTracks].some(t=>t.mode==="showing");
    film.replaceChildren();
    if(blob) {URL.revokeObjectURL(blob);blob=null}
    const track=elm("track");
    track.kind="captions";track.srclang="en";track.label="English";
    if (location.protocol==="file:") {
      blob=URL.createObjectURL(new Blob([m.vtt],{type:"text/vtt"}));
    }
    track.src=blob||m.cc;
    track.default=show;
    film.append(track);
    if (show) track.track.mode="showing";
  }

  function movie(page) {
    const m=media[page.item.video];
    activeFilm=page.item.video;
    ready=false;
    takingSeek=false;
    node("study").classList.toggle("portrait",isShort());
    node("cantPlay").hidden=true;
    film.setAttribute("aria-label",m.name);
    node("cover").src=m.poster;
    node("startLabel").textContent=(isShort()?"Play short":"Play video")+" · "+time(Math.round(m.duration));
    node("openSource").href=node("getVideo").href=movieURL(m);
    node("getVideo").textContent="MP4 · "+Number((m.bytes/1000000).toFixed(1))+" MB";
    node("getCaps").href=m.cc;
    node("getText").href=m.txt;
    film.preload="none";
    film.removeAttribute("src");
    film.load();
    captions(m);
  }

  // An explicit load() can override preload=none. Keep the file detached until a
  // viewer actually requests playback or seeks to a particular part of a guide.
  function attach(preload) {
    film.preload=preload;
    if (!film.hasAttribute("src")) film.src=movieURL(media[activeFilm]);
  }

  function playerVisible() {
    const rect=node("cinema").getBoundingClientRect();
    if (rect.top<-8 || rect.bottom>innerHeight+8) node("cinema").scrollIntoView({block:"start"});
  }

  function playNow() {
    node("still").hidden=true;
    film.removeAttribute("tabindex");
    details("");
    const id=generation;
    attach("auto");
    const promise=film.play();
    if(promise) promise.catch(err=>{
      if(id===generation && err.name!=="AbortError" && err.name!=="NotSupportedError") details("Press Play on the video to start.");
    });
  }

  function seek(t,start) {
    const at=Math.min(Math.max(0,t),media[activeFilm].duration-.02);
    closedAtEnd=false;
    details("");
    if (at>0 || start) {
      node("still").hidden=true;
      film.removeAttribute("tabindex");
      if (ready && film.readyState>=1) {
        pending=null;
        film.currentTime=at;
      } else {
        pending=at;
        attach(start?"auto":"metadata");
      }
    } else {
      node("still").hidden=false;
      film.tabIndex=-1;
      pending=null;
      if (ready) film.currentTime=0;
    }
    if (start) playNow();
  }

  function navigate(url, {start=false,how,scroll=false}={}) {
    const [group,id,step]=url.split("/");
    const page=(id&&byURL.get(group+"/"+id))||first(group)||first("factory");
    const same=page.item.video===activeFilm;
    generation++;
    const oldGroup=current?.group;
    current=page;
    stopOn=page.index;
    const focused=list.contains(document.activeElement);
    const refresh=oldGroup!==page.group||input.value!=="";
    input.value="";
    if(!same) {
      film.pause();
      movie(page);
    } else if(!start) film.pause();
    notes(page);
    if(refresh) buildList(); else highlight(true);
    if(focused) list.querySelector("[aria-current]")?.focus({preventScroll:true});
    const selected=step&&page.item.steps.find(x=>x[2]===step);
    const at=selected?selected[0]:page.item.start;
    const route=page.url+(selected?"/"+step:"");
    setHash(route,how);
    seek(at,start);
    underline(at);
    if(scroll) playerVisible();
  }

  function underline(t) {
    let count=0;
    current.item.steps.forEach((s,i)=>{if(s[0]<=t+.025) count=i});
    const anchor=node("steps").children[count]?.firstElementChild;
    if (anchor!==selectedStep) {
      if(selectedStep) mark(selectedStep,false);
      if(anchor) mark(anchor,true);
      selectedStep=anchor;
    }
    const next=lines.find(s=>t>=s.begin&&t<s.end)?.button;
    if(next!==selectedWord) {
      if(selectedWord) mark(selectedWord,false);
      if(next) {
        mark(next,true);
        if(node("transcript").open && !reader.contains(document.activeElement) && performance.now()>browseUntil) reveal(reader,next);
      }
      selectedWord=next;
    }
  }

  function follow(t) {
    if (!isShort() && (current.item.start>t+.001 || current.item.end<=t+.001)) {
      const item=inMovie().find(x=>x.start<=t+.001 && x.end>t+.001)||inMovie().at(-1);
      const page=byURL.get(path(current.group,item));
      if(page!==current) {
        current=page;
        stopOn=page.index;
        notes(page);
        highlight();
        setHash(page.url,"replace");
      }
    }
    underline(t);
  }

  function sync(t) {
    if(!current || pending!==null || takingSeek || !ready || film.seeking) return;
    if(!film.paused && !isShort() && pace.value!=="all" && !closedAtEnd) {
      const item=inMovie()[stopOn];
      if(t>=item.end-.026) {
        if(pace.value==="loop") {
          film.currentTime=item.start;
        } else {
          closedAtEnd=true;
          film.pause();
          film.currentTime=Math.max(item.start,item.end-.06);
          details(item===inMovie().at(-1)?"End of the guide. Replay the chapter or pick a new project.":"Paused at the end of this chapter. Choose Next when you’re ready.");
        }
        return;
      }
    }
    follow(t);
  }
  function tick() {
    if (film.paused || film.ended) return;
    sync(film.currentTime);
    if(!film.paused && pace.value!=="all" && !isShort()) clockID=requestAnimationFrame(tick);
  }
  function schedule() {
    cancelAnimationFrame(clockID);
    if(!film.paused) tick();
  }

  // Keep the native player for playback. A single decoded frame lets people
  // inspect the controls under the scrub bar and zoom wherever they tap.
  function enableInspection() {
    const view=node("detail"), area=node("viewPort"), canvas=node("freeze");
    const open=node("inspect"), scale=node("enlarge");
    if (typeof view.showModal!=="function" || !canvas.getContext("2d")) return;
    let zoomed=false;
    const available=()=>film.readyState>=2 && film.videoWidth>0 && !film.error;
    const refresh=()=>open.disabled=!available() || film.seeking;
    open.hidden=false;
    for(const name of ["loadeddata","emptied","seeking","seeked","canplay","error"]) film.addEventListener(name,refresh);

    function fit(x=.5,y=.5) {
      if (!view.open) return;
      // Measure before any space taken by scroll bars, including on desktop.
      const ratio=Math.min(area.offsetWidth/canvas.width,area.offsetHeight/canvas.height);
      const zoom=zoomed?(innerWidth<630?2.45:2):1;
      canvas.style.width=Math.max(1,Math.floor(canvas.width*ratio*zoom))+"px";
      canvas.style.height=Math.max(1,Math.floor(canvas.height*ratio*zoom))+"px";
      area.scrollLeft=canvas.offsetWidth*x-area.clientWidth/2;
      area.scrollTop=canvas.offsetHeight*y-area.clientHeight/2;
      view.classList.toggle("enlarged",zoomed);
      scale.textContent=zoomed?"Fit picture":"Zoom in";
      node("frameHint").textContent=zoomed?"Scroll to move. Tap to fit.":"Tap a detail to zoom in";
    }
    function enlarge(x,y) {
      zoomed=!zoomed;
      fit(x,y);
      if(zoomed)area.focus({preventScroll:true});
    }
    scale.addEventListener("click",()=>enlarge(.5,.5));
    canvas.addEventListener("click",event=>{
      const r=canvas.getBoundingClientRect();
      enlarge((event.clientX-r.left)/r.width,(event.clientY-r.top)/r.height);
    });
    let oldFocus;
    open.addEventListener("click",()=>{
      if (!available() || film.seeking) return;
      film.pause();
      canvas.width=film.videoWidth;
      canvas.height=film.videoHeight;
      canvas.getContext("2d").drawImage(film,0,0);
      const stamp=time(film.currentTime);
      node("pictureLabel").textContent=stamp;
      canvas.setAttribute("aria-label",current.item.title+" at "+stamp);
      zoomed=false;
      oldFocus=document.activeElement;
      view.showModal();
      fit();
    });
    node("return").addEventListener("click",()=>view.close());
    node("resume").addEventListener("click",()=>{view.close();playNow()});
    view.addEventListener("close",()=>{
      canvas.width=canvas.height=1;
      if(oldFocus===open && !open.disabled)open.focus({preventScroll:true});
    });
    window.addEventListener("resize",()=>fit());
    window.addEventListener("hashchange",()=>{if(view.open)view.close()});
  }
  enableInspection();

  film.addEventListener("loadedmetadata",()=>{
    if(!current || film.readyState<1) return;
    ready=true;
    if(pending!==null) {
      const t=pending;
      pending=null;
      film.currentTime=t;
    }
  });
  film.addEventListener("seeking",()=>{takingSeek=true});
  film.addEventListener("seeked",()=>{
    takingSeek=false;
    if(pending!==null || !ready) return;
    if(closedAtEnd && Math.abs(film.currentTime-current.item.end)>.11) {closedAtEnd=false;details("")}
    follow(film.currentTime);
    stopOn=current.index;
  });
  film.addEventListener("play",()=>{
    node("still").hidden=true;
    details("");
    if(closedAtEnd) {
      closedAtEnd=false;
      const next=inMovie()[current.index+1];
      film.currentTime=next?next.start:current.item.start;
    }
    schedule();
  });
  film.addEventListener("timeupdate",()=>sync(film.currentTime));
  film.addEventListener("pause",()=>cancelAnimationFrame(clockID));
  film.addEventListener("ended",()=>{
    if(!isShort() && pace.value==="loop") seek(current.item.start,true);
  });
  film.addEventListener("error",()=>{
    if(!film.error) return;
    node("still").hidden=true;
    node("cantPlay").hidden=false;
  });
  pace.addEventListener("change",()=>{stopOn=current.index;schedule()});
  node("still").addEventListener("click",()=>{playNow();film.focus({preventScroll:true})});
  node("back").addEventListener("click",()=>{seek(Math.max(0,(pending??film.currentTime)-10),true)});
  node("again").addEventListener("click",()=>navigate(current.url,{start:true,how:"replace"}));
  node("next").addEventListener("click",()=>{
    const item=inMovie()[current.index+1];
    if(item) navigate(path(current.group,item),{start:true,how:"push",scroll:true});
  });
  input.addEventListener("input",buildList);
  input.addEventListener("keydown",ev=>{
    if(ev.key==="Escape") {ev.preventDefault();input.value="";buildList()}
    if(ev.key==="Enter") {ev.preventDefault();list.querySelector("a")?.click()}
  });
  node("clear").addEventListener("click",()=>{input.value="";buildList();input.focus()});
  for(const area of [list,reader]) {
    for(const evt of ["wheel","touchstart","pointerdown"]) {
      area.addEventListener(evt,()=>{browseUntil=performance.now()+4300},{passive:true});
    }
  }
  document.addEventListener("click",ev=>{
    if(ev.defaultPrevented || ev.button>0 || ev.ctrlKey || ev.metaKey || ev.shiftKey || ev.altKey) return;
    const target=ev.target.closest("a,button");
    if(!target) return;
    if(target.dataset.search) {
      input.value=target.dataset.search;input.focus();buildList();
    } else if(target.dataset.cue!==undefined) {
      const t=Number(target.dataset.cue);
      const page=isShort()?current:byURL.get(path(current.group,inMovie().find(x=>x.start<=t+.001&&t<x.end)||current.item));
      if(page!==current) navigate(page.url,{how:"push"});
      seek(Math.max(current.item.start,t-.07),true);
      playerVisible();
    } else if(target.dataset.pick || target.dataset.to || target.closest(".topics")) {
      ev.preventDefault();
      navigate(target.hash.slice(1),{start:!target.dataset.pick,how:"push",scroll:true});
    }
  });
  window.addEventListener("hashchange",()=>{
    if(location.hash!=="#lessons") navigate(location.hash.slice(1),{scroll:true});
  });
  node("live").hidden=false;
  node("fallback").hidden=true;
  navigate(location.hash.slice(1));
  if (location.hash && location.hash!=="#lessons" && innerWidth<=880) {
    requestAnimationFrame(playerVisible);
  }
})();
