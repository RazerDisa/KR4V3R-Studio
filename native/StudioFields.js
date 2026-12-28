  if (['scenes','sceneSources','sources','audio','media','texts','filters'].includes(src)) {
    const picker=h('select',{'aria-label':label});
    const renderNames=(names,msg)=>{
      const list=[...new Set(names.filter(Boolean))];
      picker.replaceChildren(h('option',{value:''},msg || (list.length?'Выберите…':'Нет доступных источников')));
      if(a[key] && !list.includes(a[key]))picker.append(h('option',{value:a[key]},a[key]+' • недоступно'));
      for(const name of list)picker.append(h('option',{value:name},name));
      picker.value=a[key]||'';
    };
    let rev=0;
    const reload=async()=>{
      const ticket=++rev;
      try{
        let names;
        if(src==='scenes')names=(await obs('GetSceneList')).scenes.map(x=>x.sceneName).reverse();
        else if(src==='sceneSources'){
          if(!a.scene)return renderNames([],'Сначала выберите сцену');
          names=(await obs('GetSceneItemList',{sceneName:a.scene})).sceneItems.map(x=>x.sourceName);
        }else if(src==='filters'){
          if(!a.source)return renderNames([],'Сначала выберите источник');
          names=(await obs('GetSourceFilterList',{sourceName:a.source})).filters.map(x=>x.filterName);
        }else{
          const inputs=(await obs('GetInputList')).inputs;
          names=inputs.filter(x=>src==='texts'?isTextKind(x.inputKind):src==='media'?MEDIA_KINDS.includes(x.inputKind):true).map(x=>x.inputName);
          if(src==='sources')names.push(...S.scenes);
        }
        if(ticket===rev)renderNames(names);
      }catch{if(ticket===rev)renderNames([],'Нет связи со Studio. Нажмите ↻');}
    };
    picker.onchange=()=>{
      a[key]=picker.value;
      if(src==='scenes')delete a.source;
      if(src==='sources'||src==='scenes')delete a.filter;
      if(src==='scenes'||src==='sources'){
        if(a!==editState)renderMacroActions();
        renderStateFields();
      }
    };
    renderNames([],'Загрузка…');
    reload();
    return h('label',null,label,picker,h('button',{type:'button',class:'btn small',title:'Обновить список',onclick:reload},'↻'));
  }
