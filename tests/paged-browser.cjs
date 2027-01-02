// Optional visual check. Uses an isolated headless browser and rejects all network requests.
const fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const {execFileSync}=require('node:child_process');
const {createHash}=require('node:crypto');
const {chromium}=require(process.env.PLAYWRIGHT_CORE || 'playwright-core');
async function main(){
  const temp=fs.mkdtempSync(path.join(os.tmpdir(),'hj-series-'));
  let browser;
  try{
    const jp=path.join(temp,'render.jp');
    const plugin=path.resolve(__dirname,'../hajimu_plot.hjp').split(path.sep).join('/');
    fs.writeFileSync(jp,`取り込む "${plugin}" として P
var p=P["series_create"](["位置","mm",0,5],["幅","cm",-3,3])
P["series_append"](p,0,[[0,1],[1,2],[2,0],[3,null],[4,-1],[5,3]])
print(P["series_svg"](p,0,6))
print(P["series_svg"](p,0,0))
print(P["series_layer"](p,0,2))
print(P["series_layer"](p,2,2))
print(P["series_layer"](p,4,2))
`);
    const [whole,empty,...pages]=execFileSync(path.resolve(process.argv[2]),[jp],
      {cwd:temp,encoding:'utf8'}).trimEnd().split(/\r?\n/);
    browser=await chromium.launch({headless:true,...(process.env.CHROME_BIN?{executablePath:process.env.CHROME_BIN}:{})});
    const page=await browser.newPage({viewport:{width:660,height:370},deviceScaleFactor:1});
    await page.route('**/*',route=>route.abort());
    async function render(svg,layers){
      await page.setContent('<body style="margin:0">'+svg+'</body>');
      await page.evaluate(chunks=>{
        const root=document.querySelector('svg');
        for(const chunk of chunks){
          const parser=new DOMParser();
          const doc=parser.parseFromString('<svg xmlns="http://www.w3.org/2000/svg">'+chunk+'</svg>','image/svg+xml');
          root.append(document.importNode(doc.documentElement.firstElementChild,true));
        }
      },layers);
      return page.locator('svg').screenshot({animations:'disabled'});
    }
    const [a,b]=[await render(whole,[]),await render(empty,pages)];
    if(!a.equals(b))throw Error('full-render and incremental screenshots differ');
    console.log(JSON.stringify({browser:browser.version(),width:640,height:348,
      fullEqualsThreeAppendedLayers:true,pngBytes:a.length,sha256:createHash('sha256').update(a).digest('hex')}));
  }finally{
    if(browser)await browser.close();
    fs.rmSync(temp,{recursive:true,force:true});
  }
}
main().catch(e=>{console.error(e);process.exitCode=1;});
