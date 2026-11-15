from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import json, base64, os

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'docs/design'
SD=OUT/'assets/screens'; SD.mkdir(parents=True,exist_ok=True)
FONT=os.environ.get('BADGE_FONT_PATH', '/System/Library/Fonts/STHeiti Medium.ttc')
if not Path(FONT).is_file():
    raise SystemExit('Set BADGE_FONT_PATH to a font containing Chinese glyphs')
LATIN='/System/Library/Fonts/Supplemental/Arial.ttf'
records=[]
def font(n): return ImageFont.truetype(FONT,n)
def text(d,xy,s,n=14,fill=0,anchor=None):
    d.text(xy,s,font=font(n),fill=fill,anchor=anchor)
def center(d,y,s,n=16): text(d,(100,y),s,n,anchor='mt')
def line(d,y): d.line((8,y,191,y),fill=0,width=1)
def base(title,footer='B 返回       A 确认',status='82%'):
    im=Image.new('L',(200,200),255); d=ImageDraw.Draw(im)
    text(d,(8,5),title,12); text(d,(192,5),status,11,anchor='rt'); line(d,23)
    line(d,177); text(d,(8,183),footer,11)
    return im,d
def chip(d,x,y,s=3,happy=False):
    sprite=['0000000100000000','0000001110000000','0000000100000000','0001001001001000','0011111111111100','0110000000000110','0010011001100100','0110011001100110','0010000000000100','0110001001000110','0010000110000100','0011111111111100','0001001001001000','0000110001100000','0001100000110000']
    if happy: sprite[6]='0010011001100100'; sprite[7]='0110000000000110'; sprite[9]='0110010000100110';sprite[10]='0010001111000100'
    for j,row in enumerate(sprite):
        for i,c in enumerate(row):
            if c=='1':d.rectangle((x+i*s,y+j*s,x+(i+1)*s-1,y+(j+1)*s-1),fill=0)
def box(d,xy,label,selected=False,n=14):
    d.rectangle(xy,fill=0 if selected else 255,outline=0,width=1)
    x0,y0,x1,y1=xy;text(d,((x0+x1)//2,(y0+y1)//2),label,n,255 if selected else 0,'mm')
def save(key,label,im,note):
    # True 1-bit frame buffer. Glyph antialiasing is thresholded for honest e-paper geometry.
    im=im.point(lambda p:0 if p<160 else 255).convert('1')
    im.save(SD/f'{key}.png')
    records.append({'id':key,'label':label,'note':note,'data':'data:image/png;base64,'+base64.b64encode((SD/f'{key}.png').read_bytes()).decode()})

im,d=base('HiSpark','正在启动');center(d,34,'HiSpark',28);chip(d,77,76,3);center(d,133,'HiSilicon 海思',16);center(d,157,'WS53 · 开发者胸牌',12);save('boot','开机',im,'仅冷启动显示一次；正常按键唤醒直接回到上次页面。')
im,d=base('初次见面','B 稍后       A 开始');chip(d,76,36,3);center(d,89,'你好，开发者',22);center(d,124,'给胸牌起个名字',14);center(d,148,'也可以离线直接使用',12);save('welcome','首次使用',im,'允许跳过手机连接；以本地默认编号开始。')
im,d=base('HiSpark · 开发者','左右 翻页    A 菜单',status='离线');center(d,32,'三川',40);center(d,80,'SANCHUAN',15);center(d,106,'星闪 / 硬件 / 开源',13);chip(d,81,127,2);save('name','默认名牌',im,'姓名优先；离线仍可显示。默认不展示联系方式。')
im,d=base('个人名片','B 返回       A 名牌',status='示例');
try:
    from reportlab.graphics.barcode.qrencoder import QRCode
    qr=QRCode(version=3,errorCorrectLevel=1);qr.addData('https://example.com/b/HS53-032');qr.make();m=qr.modules
    scale=3;ox=(200-len(m)*scale)//2;oy=33
    for y,row in enumerate(m):
        for x,v in enumerate(row):
            if v:d.rectangle((ox+x*scale,oy+y*scale,ox+(x+1)*scale-1,oy+(y+1)*scale-1),fill=0)
except Exception:
    d.rectangle((55,35,145,125),outline=0);center(d,65,'QR',24)
center(d,140,'扫码查看公开名片',14);center(d,160,'示例链接 · 非个人资料',10);save('qr','公开名片',im,'二维码指向示例地址；正式版本仅编码用户明确选择的公开链接，保留静区。')
menus=['我的名牌','芯火伙伴','星闪互动','活动集章','会场日程','创作工具','设备设置']
for selected in range(7):
    page=selected//4;start=page*4
    im,d=base('功能菜单',f'上下 选择    A 打开',f'{page+1}/2')
    for k,item in enumerate(menus[start:start+4]):box(d,(8,31+k*35,191,59+k*35),item,start+k==selected)
    save('menu'+str(selected),'功能菜单'+('' if selected==0 else f' / {selected+1}'),im,'最多四行；选中项反白，顺序循环，无多层图标迷宫。')
im,d=base('芯火伙伴','左右 翻页    A 陪伴');center(d,31,'芯火 · Lv.02',16);chip(d,68,62,4);center(d,131,'今天点亮了 2 个火花',13);center(d,153,'休息时也会好好的',12);save('pet','芯火伙伴',im,'原创像素芯片角色。回合制互动；关闭后状态暂停。')
im,d=base('陪伴芯火','B 返回       A 喂养');chip(d,77,34,3);box(d,(10,94,190,119),'喂一颗灵感',True);box(d,(10,128,95,161),'玩一局',False,12);box(d,(105,128,190,161),'休眠',False,12);save('pet_menu','伙伴操作',im,'喂养、回合制小游戏和休眠；不设计持续动画。')
im,d=base('灵感已送达','B 返回       A 完成');chip(d,68,42,4,True);center(d,116,'芯火很开心！',20);center(d,146,'一起创造下一件作品',12);save('pet_happy','伙伴反馈',im,'一次完成画面，可选短提示音；不会强制重复刷屏。')
im,d=base('星闪互动','B 退出       A 查找',status='关闭');center(d,40,'认识身边的开发者',18);center(d,77,'主动查找，限时开启',14);center(d,105,'仅交换昵称和公开卡片',12);box(d,(26,133,174,163),'查找附近胸牌',True);save('nearby','开启互动',im,'用户按 A 才启动 60 秒发现窗口。未开启时不后台常扫。')
im,d=base('附近胸牌','B 取消       A 选择',status='发现中');box(d,(8,34,192,83),'小林 · #041',True,18);text(d,(16,91),'另一位开发者 · #118',13);center(d,127,'核对昵称与设备尾号',12);center(d,151,'距离远近仅作参考',11);save('peer','选择对象',im,'不将 RSSI 描述为准确距离；昵称相同以尾号辨别。')
im,d=base('交换请求','B 取消       A 等待',status='等待');center(d,36,'已邀请 小林',20);center(d,76,'请双方核对短码',14);center(d,99,'4821',32);center(d,146,'等待对方确认',14);save('wait_peer','双向确认',im,'对方确认前不写入名片；短码用于人工核对，不宣称加密认证。')
im,d=base('认识新朋友','B 返回       A 完成',status='已确认');chip(d,77,34,3,True);center(d,91,'已与小林交换名片',17);center(d,122,'公开名片已保存',13);center(d,149,'本次互动结束',12);save('exchange_done','交换完成',im,'仅在双方确认和数据校验完成后成功；重复请求不重复记账。')
im,d=base('暂未找到','B 返回       A 重试',status='已关闭');center(d,45,'附近还没有胸牌',18);center(d,83,'让朋友也打开星闪互动',13);center(d,109,'再试一次吧',14);center(d,151,'扫描窗口已结束',12);save('no_peers','发现超时',im,'超时停止扫描，保留明确重试入口。')
im,d=base('活动集章','左右 翻页    A 集章',status='2 / 6');
for i in range(6):
    x=14+(i%3)*60;y=38+(i//3)*58;box(d,(x,y,x+48,y+43),'★' if i<2 else str(i+1),i<2,22)
center(d,158,'记录今天的探索',12);save('stamps','集章册',im,'六站示例；本地持久化，仅首次有效站点确认增加计数。')
im,d=base('发现活动站点','B 取消       A 领取',status='SLE');center(d,38,'开源实验室',22);center(d,80,'站点 #03',16);center(d,110,'已完成现场挑战',14);center(d,147,'领取这一站的印章',12);save('station','站点确认',im,'基线以星闪站点换取令牌；NFC 为可选硬件。')
im,d=base('新印章已点亮','B 返回       A 完成',status='3 / 6');center(d,37,'★',56);center(d,107,'开源实验室',20);center(d,144,'已保存到集章册',13);save('stamp_done','集章成功',im,'重复领取提示已经拥有；不增加积分。')
im,d=base('会场日程 · 示例','左右 翻页    A 详情',status='缓存');text(d,(10,37),'13:30—14:15',17);text(d,(10,66),'AI 编程 × 星闪胸牌',16);text(d,(10,92),'创作教室 A',13);line(d,118);text(d,(10,130),'15:00  开源作品分享',13);text(d,(10,154),'更新于 09:00 · 示例',10);save('agenda','离线日程',im,'日程为示例，不代表已确认活动安排；展示缓存更新时间。')
im,d=base('课程详情 · 示例','B 返回       A 收藏');center(d,36,'AI 编程体验课',19);center(d,72,'45 分钟 · 创作教室 A',13);text(d,(14,105),'01 设计你的名牌',13);text(d,(14,129),'02 加入按键交互',13);text(d,(14,153),'03 与邻座交换消息',13);save('agenda_detail','课程详情',im,'收藏仅本地；没有 RTC 校时时不承诺定时提醒。')
im,d=base('HiSpark 创作工具','B 返回       A 课程');center(d,36,'把想法变成作品',19);chip(d,77,72,3);center(d,132,'USB 连接电脑后开始',13);center(d,154,'画面 / 按键 / 星闪',12);save('tools','创作入口',im,'统一课程入口；USB 转 UART 通道，不假设原生拖拽磁盘。')
im,d=base('课程进度','B 返回       A 下一步',status='1 / 3');text(d,(12,40),'第一步：我的名牌',17);text(d,(12,80),'修改文字与像素图案',14);text(d,(12,107),'编译并下载到胸牌',14);box(d,(15,139,185,165),'查看下一步',True,13);save('workshop','课堂任务',im,'配套离线工具包、示例工程、固件恢复入口。')
im,d=base('设备设置','上下 选择    A 打开');box(d,(8,32,192,61),'连接手机',True);text(d,(16,76),'省电模式   名牌优先',13);text(d,(16,108),'声音       关闭',13);text(d,(16,140),'版本与设备信息',13);save('settings','设置',im,'声音默认关闭；设置不隐式开启无线。')
im,d=base('连接手机','B 取消       A 等待',status='BLE');center(d,34,'在手机中选择',15);center(d,61,'HiSpark-032',23);center(d,99,'确认码  4821',20);center(d,139,'两端确认后再写入',13);center(d,157,'连接窗口 120 秒',11);save('connect','绑定确认',im,'手机为 Central、胸牌为 Peripheral；连接窗口结束自动关闭。')
im,d=base('内容已更新','B 返回       A 名牌',status='完成');center(d,42,'新名牌准备好了',20);chip(d,77,82,3,True);center(d,144,'已保存 · 离线可显示',13);save('synced','同步成功',im,'先完整接收并校验，再原子切换；失败时保留原页面。')
im,d=base('电量不足','B 返回       A 名牌',status='8%');center(d,41,'该充电了',24);center(d,88,'已暂停无线与外设供电',13);center(d,116,'名牌仍然可见',17);center(d,150,'请连接 USB-C',13);save('lowbattery','低电保护',im,'百分比只作 UX 阈值示例；正式阈值由电池曲线和电源测试确定。')
im,d=base('更新固件','更新中，请保持供电',status='USB');center(d,37,'正在写入',23);d.rectangle((20,90,180,112),outline=0,width=1);d.rectangle((23,93,101,109),fill=0);center(d,125,'52%',20);center(d,153,'更新完成后自动重启',11);save('update','固件更新',im,'按阶段更新进度，避免每 1% 都刷新电子纸。')
im,d=base('更新未完成','B 返回       A 重试',status='恢复');center(d,41,'请重新连接 USB',20);center(d,87,'原有名牌资料已保留',13);center(d,115,'使用电脑恢复工具重试',13);center(d,151,'错误 E02 · 示例',11);save('update_fail','恢复路径',im,'可恢复启动、断电恢复能力须按实际 SDK 与分区验证。')
im,d=base('佩戴锁定','长按 B 2 秒解锁',status='低功耗');center(d,38,'三川',40);center(d,86,'SANCHUAN',15);chip(d,77,118,3);save('locked','佩戴锁定',im,'锁定时短按不执行；长按 B 释放后恢复，避免误操作。')
im,d=base('HiSpark','已关机 · 画面保留',status='OFF');center(d,37,'三川',40);center(d,86,'SANCHUAN',15);chip(d,77,116,3);save('off','关机保留',im,'软件休眠可先更新状态；硬切电可能来不及刷新，不保证 OFF 字样出现。')

manifest={'width':200,'height':200,'bitDepth':1,'screens':records}
(OUT/'screens.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2))
atlas_records=[r for r in records if not (r['id'].startswith('menu') and r['id']!='menu0')]
cols=5;cellw=248;cellh=264;rows=(len(atlas_records)+cols-1)//cols
atlas=Image.new('RGB',(cols*cellw+48,rows*cellh+102),'#f3f0e9');a=ImageDraw.Draw(atlas)
text(a,(24,20),'HiSpark × 海思 / WS53 胸牌屏幕规范',26,fill='#202020')
text(a,(24,58),'200 × 200 px · 1-bit · 设计模拟，非设备实测',14,fill='#65605c')
for i,r in enumerate(atlas_records):
    x=24+(i%cols)*cellw;y=96+(i//cols)*cellh
    atlas.paste(Image.open(SD/(r['id']+'.png')).convert('RGB'),(x,y))
    text(a,(x,y+211),r['label'],15,fill='#202020')
    text(a,(x,y+235),r['id'],11,fill='#77716a')
atlas.save(OUT/'screen-atlas.png')
print(json.dumps({'screens':len(records),'atlas_screens':len(atlas_records),'atlas_size':atlas.size},ensure_ascii=False))
