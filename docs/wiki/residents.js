'use strict';

const $ = id => document.getElementById(id);
const art = '../../Unreal/Aincrad/Design/';
const residents = 'Residents/FirstFloor/';
const kinds = [
  ['牌面', residents + 'Portraits/'],
  ['无发三视图', residents + 'HeadStudies/Bare/'],
  ['带发三视图', residents + 'HeadStudies/Hair/'],
  ['全身三视图', 'Characters/AF/ThreeViews/'],
  ['职业装裁片图', 'Characters/AF/Tailoring/'],
];
// Each plate uses the selected portrait. The other four sheets share its source ID.
const cast = [
  ['A01','陶艺师','THE POTTER','I','#123e44','50% 18%',
    '看颊峰、圆润的颏底与前额偏分，核对发夹和青玉耳坠。','端壶时看交领是否翻开，皮围裙的肩带与后腰系带是否贴合。',
    'M-6-9H6L4-5C15 2 7 7 5 9H-5C-7 7-15 2-4-5ZM-4-5H4M-8 0Q0 4 8 0'],
  ['A02','信使','THE COURIER','II','#602e2c','56% 35%',
    '从眼裂、鼻翼看到高马尾的束根，留意红绸和金扣。','递信时看短披肩与肩带的上下关系，挎包负重侧以角色配方为准。',
    'M-10-7H10V7H-10ZM-10-7L0 1 10-7M-10 7L-3-1M10 7L3-1'],
  ['A03','药师','THE APOTHECARY','III','#384566','43% 23%',
    '看卵形脸、唇峰和高发髻，再核对兰花与发簪的落点。','举瓶时看宽袖的袖底下垂，背面核对浅色内衫与靛蓝长襟。',
    'M-4-10H4M-3-10V-4C-14 5-7 10 0 10S14 5 3-4V-10M-7 2Q-3-1 0 2T7 2M-2 5H-1'],
  ['A04','侦察员','THE SCOUT','IV','#244537','51% 12%',
    '核对下颌宽度、眉部疤痕与银色侧辫的收束。','举镜时看前臂能否通过肩口，短披肩和星徽在背后是否居中。',
    'M-9 4L5-7 10 0-5 7ZM-9 4L-11 6-8 10-5 7M0-3L5 2M0 5V10'],
  ['K01','铁匠','THE SMITH','V','#572b25','52% 9%',
    '注意上睑、耳下颌角和短发下的轮廓。铁匠朝左，保留原有方向。','挥锤时核对皮围裙的交叉背带和工具袢，工具不应随袖口转动。',
    'M-10-3L1-10 6-3-5 4ZM-2 2L5 11 8 9 1 0M-7-5L-2 2'],
  ['K02','果商','THE FRUITERER','VI','#4d4523','48% 10%',
    '看颊面体积、窄下巴和发带，核对栗发与绿眼。','递果时看白袖和背心贴边，转到背面检查后中缝与调节袢。',
    'M0-4C-12-9-11 6-4 10L0 9 4 10C11 6 12-9 0-4ZM0-4L-2-10M0-6Q2-12 8-10Q6-5 0-6'],
  ['K03','卫队长','THE CAPTAIN','VII','#253754','50% 6%',
    '从额头大弧线看到下颌转折与颏前点，核对银发和冷蓝眼。','抬手时检查肩甲叠层。单披风挂在本人右肩，前后视图的画面位置相反。',
    'M0-11L9-7V0Q8 7 0 11Q-8 7-9 0V-7ZM0-7V7M-5-2H5'],
  ['K04','乐师','THE MINSTREL','VIII','#472d51','51% 7%',
    '看眉头、下睑弧度、长发层次和金色耳穗。','拨弦时检查宽袖腕口和长袍前摆，后片应从腰节连续下落。',
    'M-8-8Q-13 6 0 7Q13 6 8-8M-9-6H9M-4-6V5M0-6V10M4-6V5M-5 10H5'],
].map(([id,name,title,number,tone,align,face,outfit,glyph]) =>
  ({id,name,title,number,tone,align,face,outfit,glyph}));

const url = (person, kind) => art + kinds[kind][1] + person.id + '.png';
const options = kinds.map(([name], i) => `<option value="${i}">${name}</option>`).join('');
const viewer = $('viewer');
let selected = 0;
let compare = false;
let pair = [1,2];
let large = 0;
let deckScroll = 0;

function card(person) {
  return `<img src="${url(person,0)}" alt="${person.name}牌面">
    <svg class="frame" viewBox="0 0 240 390" aria-hidden="true">
      <use href="#frame"/>
      <path transform="translate(120 311)" d="${person.glyph}" stroke-width="1.5"/>
      <text x="120" y="29" class="number">${person.number}</text>
      <text x="122" y="352" class="name">${person.name}</text>
      <text x="121" y="368" class="english">${person.title}</text>
    </svg>`;
}

function paintCard(node, person) {
  node.className = 'card';
  node.style.setProperty('--tone',person.tone);
  node.style.setProperty('--align',person.align);
  node.innerHTML = card(person);
}

for (const person of cast) {
  const a = document.createElement('a');
  a.href = '#' + person.id;
  a.setAttribute('aria-label',person.id + ' ' + person.name + '，打开对照图');
  paintCard(a,person);
  $('deck').append(a);
}
$('kind').innerHTML = options;

function drawBoard() {
  const person = cast[selected];
  const indices = compare ? pair : [1,2,3,4];
  $('compare').textContent = compare ? '全部图稿' : '双图对照';
  $('compare').setAttribute('aria-pressed',String(compare));
  $('board').classList.toggle('single',compare && pair.every(i => i >= 1 && i <= 3));
  $('board').replaceChildren(...indices.map((kind, index) => {
    const figure = document.createElement('figure');
    const src = url(person,kind);
    const title = kinds[kind][0];
    figure.innerHTML = `<figcaption>
      ${compare ? `<select aria-label="对照图 ${index+1}">${options}</select>` : title}
      <a href="${src}" target="_blank" rel="noopener" aria-label="打开${title}原图">原图 ↗</a>
      </figcaption>
      <button class="plate${kind===0?' portrait':''}" aria-label="放大${title}">
        <img alt="${person.name}${title}" src="${src}">
      </button>`;
    if (!compare && kind === 3) {
      const shortcut = document.createElement('button');
      shortcut.className = 'shortcut';
      shortcut.textContent = '全身与裁片对照　↗';
      shortcut.onclick = () => {
        pair = [3,4];
        compare = true;
        drawBoard();
        $('board').querySelector('select').focus();
      };
      figure.append(shortcut);
    }
    const picker = figure.querySelector('select');
    if (picker) {
      picker.value = kind;
      picker.onchange = () => {
        const value = Number(picker.value);
        if (pair[1-index] === value) pair[1-index] = pair[index];
        pair[index] = value;
        drawBoard();
        $('board').querySelectorAll('select')[index].focus({preventScroll:true});
      };
    }
    figure.querySelector('button').onclick = () => openLarge(kind);
    return figure;
  }));
}

function display() {
  const index = cast.findIndex(p => p.id === location.hash.slice(1).toUpperCase());
  const wasDeck = !$('gallery').hidden;
  if (wasDeck && index >= 0) deckScroll = window.scrollY;
  $('gallery').hidden = index >= 0;
  $('detail').hidden = index < 0;
  if (index < 0) {
    if (viewer.open) viewer.close();
    document.title = '首层居民塔罗牌 · 风见原野 Wiki';
    if (!wasDeck) {
      window.scrollTo(0,deckScroll);
      $('deck').children[selected].focus({preventScroll:true});
    }
    return;
  }
  selected = index;
  const person = cast[index];
  document.title = person.name + ' · 首层居民塔罗牌';
  $('detail').classList.toggle('enter',wasDeck && !document.hidden);
  $('person').innerHTML = `<small>${person.id}</small>${person.name}`;
  paintCard($('front'),person);
  $('face').textContent = person.face;
  $('outfit').textContent = person.outfit;
  $('angle').textContent = '头部 · 正面 / ' + (person.id === 'K01' ? '左斜 / 左侧' : '右斜 / 右侧');
  drawBoard();
  if (viewer.open) openLarge(large);
  else {
    window.scrollTo(0,0);
    if (wasDeck) $('back').focus({preventScroll:true});
  }
}

function step(delta) {
  const person = cast[(selected + delta + cast.length) % cast.length];
  history.replaceState(null,'','#'+person.id);
  display();
}
function setZoom(full) {
  $('stage').classList.toggle('full',full);
  $('scale').textContent = full ? '适应窗口' : '原始尺寸';
  const stage = $('stage');
  stage.scrollTo(Math.max(0,(stage.scrollWidth-stage.clientWidth)/2),0);
}
function openLarge(kind) {
  large = kind;
  const person = cast[selected];
  const src = url(person,kind);
  $('kind').value = kind;
  $('view-title').textContent = person.id + '　' + person.name;
  $('source').href = src;
  const img = new Image();
  img.alt = person.name + kinds[kind][0];
  img.src = src;
  $('stage').replaceChildren(img);
  if (!viewer.open) viewer.showModal();
  setZoom(false);
}

$('compare').onclick = () => { compare = !compare; drawBoard(); };
$('front').onclick = () => openLarge(0);
$('kind').onchange = () => openLarge(Number($('kind').value));
$('close').onclick = () => viewer.close();
$('scale').onclick = $('stage').onclick = () => setZoom(!$('stage').classList.contains('full'));
$('prev').onclick = $('prev-large').onclick = () => step(-1);
$('next').onclick = $('next-large').onclick = () => step(1);
document.addEventListener('keydown', event => {
  if ($('detail').hidden || event.altKey || event.ctrlKey || event.metaKey) return;
  if (event.key === 'Escape' && !viewer.open) location.hash = 'cards';
  if (event.target.tagName === 'SELECT') return;
  if (['ArrowLeft','ArrowRight'].includes(event.key)) {
    event.preventDefault();
    step(event.key === 'ArrowRight' ? 1 : -1);
  }
});
document.addEventListener('visibilitychange', () => {
  if (document.hidden) $('detail').classList.remove('enter');
});
window.addEventListener('hashchange',display);
display();
