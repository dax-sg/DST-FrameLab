"""Fast deterministic tests. No sockets, game process or real delay."""
import unittest
from shard_spacing import analyze, wait_remaining, start_pair, start_dynamic

def trace(listen, first, retry):
    cave = {"dial": [first], "ready": [30]}
    if retry:
        cave.update(dial=[first, first+5.1], retry=[first+.1])
    return {"Master": {"listen": [listen], "ready": [30]}, "Caves": cave}

class Timing(unittest.TestCase):
    def test_local_reconnect(self):
        d=analyze({"late": trace(17.01, 15.45, True), "ok": trace(16, 15.94, False)})
        self.assertEqual(d["target_spacing_s"], 1.7)
        self.assertEqual(d["reconnect_intervals_s"], [5.0])
    def test_staggered_retry(self):
        failed=trace(18.0827,16.2953,True)
        failed["timing"]={"actual":1.70194}
        result=analyze({"spaced":failed})
        self.assertEqual(result["target_spacing_s"],2)
        self.assertAlmostEqual(result["observations"][0]["dial_relative_to_listen_s"],-.0855)
    def test_no_need(self):
        for data in ({}, {"a": trace(15, 13, False)}, {"a": trace(13, 14, True)},
                     {"a": trace(20, 14, True)}):
            self.assertEqual(analyze(data)["target_spacing_s"], 0.0)
    def test_bad_clock(self):
        for value in (-1, True, float("nan"), float("inf"), "2.1"):
            with self.assertRaises(ValueError):
                analyze({"a": trace(value, 14, True)})
        with self.assertRaises(ValueError):
            analyze({"a": trace(15, 29, True)})
        data=trace(15,14,True)
        data["Caves"]["retry"]=[11]
        with self.assertRaises(ValueError):
            analyze({"a":data})
    def test_coordination(self):
        now=[10.]
        calls=[]
        class Handle:
            def __init__(self):
                self.start=now[0]
                now[0]+=0.25
            def poll(self):return None
        def launch(name):
            calls.append(name)
            return Handle()
        def wait(dt):now[0]+=dt
        for target,delta,pause in ((0,.25,0),(.1,.25,0),(1.7,1.7,1.45),(2,2,1.75)):
            calls.clear()
            result=start_pair(launch,target,clock=lambda:now[0],wait=wait)
            self.assertEqual(calls,["Master","Caves"])
            self.assertEqual((result["actual"],result["requested_wait"]),(delta,pause))
        calls.clear()
        with self.assertRaises(ValueError):
            start_pair(launch,2.2)
        self.assertFalse(calls)
        Handle.poll=lambda self: 1 if now[0]-self.start>1 else None
        with self.assertRaises(RuntimeError):
            start_pair(launch,1.6,clock=lambda:now[0],wait=wait)
        self.assertEqual(calls,["Master"])
    def test_dynamic(self):
        def run(delay, history, marker="LOADING LUA", fail=None):
            calls=[]
            now=[100.0]
            class Handle:
                def __init__(self):self.start=now[0]
                def poll(self):return 1 if fail and now[0]-self.start>=fail else None
            def start(name):
                calls.append(name)
                h=Handle()
                now[0]+=.12
                return h
            def read(m):
                if now[0]-m.start<delay:return "LOADING LUA SUCCESS\n"
                return "[00:00:01]: "+marker+"\r\n"
            def wait(t):now[0]+=t
            result=start_dynamic(start,history,read,clock=lambda:now[0],wait=wait)
            self.assertEqual(calls,["Master","Caves"])
            self.assertLessEqual(result["actual"],2.80001)
            return result
        sample=trace(16.6,15,True)
        sample["Master"]["lua"]=[1.8]
        h={"recent":sample}
        fast=run(.7,h)
        slow=run(2.2,h)
        self.assertEqual(fast["trigger"],"lua")
        self.assertAlmostEqual(fast["actual"],fast["observed_lua_s"]+.25,places=4)
        self.assertGreater(slow["actual"],fast["actual"]+1)
        self.assertEqual(run(20,h)["trigger"],"timeout")
        self.assertEqual(run(.1,{},marker="[Shard] Shard server started on port")["trigger"],"listening")
        self.assertEqual(run(.1,{},marker="RemoteCommandInput: LOADING LUA")["trigger"],"timeout")
        with self.assertRaises(RuntimeError):run(1,h,fail=.35)
        skip=trace(11,14,False)
        skip["Master"]["lua"]=[2]
        self.assertEqual(run(.3,{"a":skip})["actual"],.12)
        with self.assertRaises(ValueError):
            skip["Master"]["lua"]=[-1]
            run(.3,{"a":skip})
    def test_only_remaining(self):
        calls=[]
        wait_remaining(1.7, 0.3, calls.append)
        wait_remaining(1.7, 2.0, calls.append)
        self.assertEqual(calls, [1.4])
        with self.assertRaises(ValueError):
            wait_remaining(5.0, 0, calls.append)

if __name__=="__main__":
    unittest.main()
