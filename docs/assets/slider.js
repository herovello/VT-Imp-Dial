// Turns every .slider into a carousel: Previous/Next buttons, dots, arrow keys.
for (const slider of document.querySelectorAll(".slider")) {
  const track = slider.querySelector(".slides");
  const slides = [...track.children];
  const prev = slider.querySelector(".prev");
  const next = slider.querySelector(".next");
  const dots = slider.querySelector(".dots");
  const dotButtons = slides.map((s, i) => {
    const b = document.createElement("button");
    b.type = "button";
    b.setAttribute("aria-label", `Show ${s.querySelector("b")?.textContent || "slide " + (i + 1)}`);
    b.addEventListener("click", () => go(i));
    dots.append(b);
    return b;
  });
  const current = () => Math.round(track.scrollLeft / track.clientWidth);
  const go = (i) => track.scrollTo({ left: Math.max(0, Math.min(slides.length - 1, i)) * track.clientWidth });
  const update = () => {
    const i = current();
    dotButtons.forEach((b, j) => b.setAttribute("aria-current", String(i === j)));
    prev.disabled = i === 0;
    next.disabled = i === slides.length - 1;
  };
  prev.addEventListener("click", () => go(current() - 1));
  next.addEventListener("click", () => go(current() + 1));
  track.tabIndex = 0;
  track.addEventListener("keydown", (e) => {
    if (e.key === "ArrowLeft") { e.preventDefault(); go(current() - 1); }
    if (e.key === "ArrowRight") { e.preventDefault(); go(current() + 1); }
  });
  track.addEventListener("scroll", () => requestAnimationFrame(update), { passive: true });
  update();
}
