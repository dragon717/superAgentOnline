// One resident, one versioned face. Ignore the optional independent hair
// section on import. Keep all state untouched until every control validates.
export function exchangeFace(button,read,limits,apply){
 const root=document.createElement('dialog');root.id='afExchange';
 root.setAttribute('aria-labelledby','afSheetTitle');
 root.innerHTML='<strong id="afSheetTitle"></strong><p>复制当前参数，或把同一位居民的配方粘贴到这里。只更换五官，保留发型、表情和妆容。</p>'+
    '<textarea id="afText" aria-label="AF 脸型配方 JSON" autocapitalize="off" autocomplete="off" spellcheck="false"></textarea>'+
    '<output id="afResult" role="status"></output><div><button data-id="close">关闭</button>'+
    '<button data-id="copy">复制当前</button><button data-id="apply">应用配方</button></div>';
 document.body.append(root);
 const area=root.querySelector('textarea'),status=root.querySelector('output');
 const key=k=>root.querySelector('[data-id="'+k+'"]');
 let saved='';
 root.addEventListener('keydown',e=>e.stopPropagation());
 button.onclick=()=>{
    const face=read();saved=JSON.stringify(face,null,2);
    root.querySelector('strong').textContent=face.code+' · 交换脸型';
    status.value='AF 1　/　50 项　/　仅本次会话';
    root.showModal();area.value=saved;area.focus();area.select();
 };
 key('close').onclick=()=>root.close();
 key('copy').onclick=async()=>{
    area.value=saved;area.focus();area.select();
    try{await navigator.clipboard.writeText(saved);status.value='已复制。可到桌面 F9 的「塑形」页点粘贴。'}
    catch{status.value='文本已选中，请使用系统的复制操作。'}
 };
 key('apply').onclick=()=>{
    try{
       if(area.value.length>65536)throw Error('配方过长');
       const obj=JSON.parse(area.value);
       if(obj?.version!==1||typeof obj.values!=='object'||!obj.values||Array.isArray(obj.values))throw Error('无法识别这份配方');
       if(obj.code!==read().code)throw Error('居民编号不符，已保留原值');
       const fields=limits(),result={};
       if(Object.keys(obj.values).length!==fields.length||fields.length!==50)throw Error('请提供完整的 50 项参数');
       for(const [name,min,max] of fields){
          const v=obj.values[name];
          if(!Number.isFinite(v)||v<min||v>max)throw Error('请核对 '+name+' 的取值');
          result[name]=Math.round(v*1000)/1000;
       }
       apply(result);root.close();
    }catch(e){status.value=e instanceof SyntaxError?'JSON 格式有误，已保留原值':e.message}
 };
}
