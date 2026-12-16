const keys = {
  Enter:13, NumpadEnter:13, Escape:27, Space:32, ArrowLeft:37, ArrowRight:39, ArrowDown:40,
  KeyA:65, KeyD:68, KeyS:83, KeyP:80, KeyR:82, KeyM:77, KeyC:67,
};

function controls(state, onAction, toggleFPS, pause) {
  const {game,values} = state;
  const canvas = document.querySelector('canvas');
  const button = code => {
    if (state.overlay) return;
    const before = values[MODE];
    game.button(code,1);
    onAction(before,code===82);
  };
  window.addEventListener('keydown',e=>{
    if (state.overlay || e.altKey || e.ctrlKey || e.metaKey || (!keys[e.code] && e.code!=='KeyF')) return;
    e.preventDefault();
    if (e.repeat) return;
    if (e.code==='KeyF') toggleFPS();
    else button(keys[e.code]);
  });
  window.addEventListener('keyup',e=>{
    if (keys[e.code]) game.button(keys[e.code],0);
  });

  // One finger steers relative to where the drag began. Pull down to fold,
  // then slide up or release to glide. A tap launches or resumes a flight.
  let touch = null;
  const target = e => (e.clientX/canvas.clientWidth-.5)*22;
  canvas.addEventListener('pointerdown',e=>{
    e.preventDefault();
    if (!e.isPrimary || (e.button!==0 && e.button!==2)) return;
    canvas.setPointerCapture(e.pointerId);
    if (e.pointerType === 'touch') {
      if (values[MODE]!==FLYING) { button(13); game.button(13,0); }
      touch = {id:e.pointerId,x:e.clientX,y:e.clientY,start:values[PLAYER_X]};
      game.steer(touch.start,1);
    } else {
      game.steer(target(e),0);
      button(e.button===0 ? 1 : 2);
    }
  });
  canvas.addEventListener('pointermove',e=>{
    if (!e.isPrimary) return;
    if (e.pointerType!=='touch') game.steer(target(e),0);
    else if (touch?.id===e.pointerId) {
      game.steer(touch.start + 32*(e.clientX-touch.x)/canvas.clientWidth,1);
      const dive = e.clientY-touch.y > Math.min(60,canvas.clientHeight*.09);
      game.button(40,Number(dive));
    }
  });
  function release(e) {
    if (!e.isPrimary) return;
    if (e.pointerType==='touch') {
      game.button(40,0);
      touch=null;
    } else {
      game.button(1,0);
      game.button(2,0);
    }
  }
  canvas.addEventListener('pointerup',release);
  canvas.addEventListener('pointercancel',release);
  canvas.addEventListener('contextmenu',e=>e.preventDefault());
  pause.addEventListener('click',()=>button(80));

  let connected = false, allowed = !!navigator.getGamepads;
  return function pollGamepad() {
    if (!allowed) return;
    let pad;
    try { pad = navigator.getGamepads().find(p=>p?.mapping==='standard'); }
    catch { allowed=false; return; }
    if (!pad && !connected) return;
    connected = !!pad;
    const down = i => pad?.buttons[i]?.pressed;
    const buttons = (down(0)?4096:0) | (down(9)?16:0) | (down(8)?32:0)
                  | (down(14)?4:0) | (down(15)?8:0);
    const before = values[MODE];
    game.pad(buttons, Math.round((pad?.axes[0] || 0)*32767));
    if (values[MODE]!==before) onAction(before,false);
  };
}
