const { clock } = require('./hub');
const label = ts => clock(ts*1000,true).slice(0,-3);
function stats(points,i) {
  let lo=Infinity, hi=-Infinity, sum=0;
  for (const point of points) {
    const n=point[i]; lo=Math.min(lo,n); hi=Math.max(hi,n); sum+=n;
  }
  return {lo,hi,text:lo.toFixed(1)+' – '+hi.toFixed(1)+'  ·  均值 '+(sum/points.length).toFixed(1)};
}
module.exports = {
  range(e) {
    this.selected=0;
    this.setData({hours:Number(e.currentTarget.dataset.hours)},()=>this.drawHistory(true));
  },
  inspect(e) {
    if (!this.plot || !this.plot.length) return;
    const x=e.detail.x;
    const point=this.plot.reduce((best,p)=>Math.abs(p.x-x)<Math.abs(best.x-x)?p:best);
    this.selected=point.ts;
    this.drawHistory(true);
  },
  drawHistory(force) {
    const {topic,hours,theme}=this.data;
    const data=wx.getStorageSync('iot_samples_'+topic) || [];
    const end=Math.floor(Date.now()/1000), start=end-hours*3600;
    const signature=[topic,hours,theme,Math.floor(end/60),(data[data.length-1]||[])[0]].join('/');
    if (!force && this.signature===signature) return;
    const points=data.filter(p=>p[0]>=start);
    this.plot=[];
    if (!points.length) { this.setData({samples:0}); this.signature=signature; return; }
    const single = points[0].length <= 2;
    const temp=stats(points,1), hum=single?null:stats(points,2);
    const chosen=points.find(p=>p[0]===this.selected) || points[points.length-1];
    const patch={samples:points.length,from:label(start),to:label(end)};
    if (single) {
      patch.luxRange=temp.text;
      patch.point=label(chosen[0])+'   '+chosen[1]+' lux';
    } else {
      patch.tempRange=temp.text; patch.humRange=hum.text;
      patch.point=label(chosen[0])+'   '+chosen[1]+'℃  /  '+chosen[2]+'%';
    }
    this.setData(patch,()=>{
      this.createSelectorQuery().select('#trend').boundingClientRect(rect=>{
        if (!rect || !rect.width) return;
        this.signature=signature;
        const ctx=wx.createCanvasContext('trend',this);
        const w=rect.width,h=rect.height,pad=36;
        const x=ts=>pad+(ts-start)/(end-start)*(w-pad-6);
        const dark=theme==='dark';
        ctx.setFontSize(10); ctx.setLineWidth(1);
        ctx.setStrokeStyle(dark?'#3a3b3c':'#cbd5e1');
        ctx.beginPath();ctx.moveTo(x(chosen[0]),5);ctx.lineTo(x(chosen[0]),h-5);ctx.stroke();
        this.plot=points.map(p=>({ts:p[0],x:x(p[0])}));
        const series = single
          ? [{stat:temp, idx:1, color: dark?'#e7c37d':'#d97706'}]
          : [{stat:temp, idx:1, color: dark?'#e3b58e':'#de692c'},
             {stat:hum, idx:2, color: dark?'#9fc3df':'#167ad3'}];
        series.forEach((s,i)=>{
          const {lo,hi}=s.stat;
          const top=i*h/series.length+10,bottom=(i+1)*h/series.length-10;
          const y=n=>hi===lo?(top+bottom)/2:bottom-(n-lo)/(hi-lo)*(bottom-top);
          ctx.setFillStyle(dark?'#9b9b9b':'#66768b');ctx.setLineWidth(1);
          ctx.setStrokeStyle(dark?'#2a2b2c':'#e7edf3');
          for (const n of hi===lo?[hi]:[lo,hi]) {
            ctx.fillText(n.toFixed(1),0,y(n)+3);
            ctx.beginPath();ctx.moveTo(pad,y(n));ctx.lineTo(w,y(n));ctx.stroke();
          }
          ctx.setStrokeStyle(s.color);ctx.setFillStyle(s.color);ctx.setLineWidth(2);
          // 按屏幕像素合并点，保留峰谷；超过两分钟的采集空档断线。
          const bins=[];
          for (const p of points) {
            const px=Math.round(x(p[0])), py=y(p[s.idx]), last=bins[bins.length-1];
            if (last && last.px===px && p[0]-last.ts<=120) {
              last.min=Math.min(last.min,py);last.max=Math.max(last.max,py);last.ts=p[0];last.py=py;
            } else bins.push({px,py,ts:p[0],first:p[0],min:py,max:py});
          }
          ctx.beginPath();
          bins.forEach((b,j)=>{
            if (!j || b.first-bins[j-1].ts>120) ctx.moveTo(b.px,b.py);
            ctx.lineTo(b.px,b.min);ctx.lineTo(b.px,b.max);ctx.lineTo(b.px,b.py);
            ctx.fillRect(b.px-1,b.py-1,2,2);
          });
          ctx.stroke();ctx.beginPath();ctx.arc(x(chosen[0]),y(chosen[s.idx]),4,0,Math.PI*2);ctx.fill();
        });
        ctx.draw();
      }).exec();
    });
  }
};
