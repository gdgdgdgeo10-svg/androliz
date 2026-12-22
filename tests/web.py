import json
import os
import subprocess
import time
import urllib.error
import urllib.request
from io import BytesIO
from PIL import Image

url = 'http://127.0.0.1:8787'
origin = os.environ.get('ANDROLIZ_WEB_ORIGIN', url)
secret = open(os.environ['ANDROLIZ_WEB_KEY_FILE']).read().strip() if origin != url else ''

def api(op, site=origin, token=secret, **fields):
    req = urllib.request.Request(url+'/api',json.dumps(dict(op=op,**fields)).encode(),
        {'Content-Type':'application/json','Origin':site,'X-Androliz':'1','X-Androliz-Key':token})
    return urllib.request.urlopen(req,timeout=10)

def focus(name):
    for _ in range(25):
        result = subprocess.check_output(['adb','-e','shell','dumpsys window | grep mCurrentFocus'],timeout=10,text=True)
        if name in result:
            print(result.strip())
            return
        time.sleep(1)
    raise RuntimeError('No focus for '+name)

for site,key,status in [('https://invalid.example',secret,403),(origin,'wrong',401)]:
    try:
        api('frame',site,key)
    except urllib.error.HTTPError as error:
        assert error.code == status
    else:
        raise AssertionError('Request should have been rejected')

for _ in range(50):
    with api('frame') as response:
        if response.headers.get_content_type()=='image/jpeg':
            frame = Image.open(BytesIO(response.read()))
            w,h = frame.size
            assert frame.convert('L').crop((0,h//10,w,9*h//10)).getextrema()[1]>18
            print('Web image verified',w,h)
            break
    time.sleep(1)
else:
    raise RuntimeError('Missing web image')
with api('settings'): pass
focus('com.android.settings')
with api('key', key='GoHome'): pass
focus('launcher')
print('Web controls and access checks passed')
