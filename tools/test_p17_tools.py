"""Offline tests. No game invocation and no disk writes."""
import unittest

import check_game
import image_audit as audit
import profile_report as profile
import trip_guard as trip


class Profile(unittest.TestCase):
    def setUp(self):
        self.db=check_game.manifest()
        self.entry=self.db["768999"]
        self.row=dict(profile="768999",version_txt="768999",role="client",
                      sha256=self.identity("client"),scripts_sha256=self.entry["scripts_sha256"][0])

    def identity(self,role):
        return next(i["sha256"] for i in self.entry["binaries"] if i["role"]==role)

    def test_versions(self):
        self.assertEqual(profile.classify(self.db,self.row),[])
        self.assertTrue(profile.classify(self.db,dict(self.row,version_txt="999999")))
        self.assertTrue(profile.classify(self.db,dict(self.row,sha256="f"*64)))
        self.assertTrue(profile.classify(self.db,dict(self.row,scripts_sha256="0"*64)))

    def test_wrong_role(self):
        for who,kind in profile.LABELS.items():
            for actual in profile.LABELS.values():
                reasons=profile.classify(self.db,dict(self.row,role=who,sha256=self.identity(actual)))
                self.assertEqual(not reasons,kind==actual)

    def test_profile_metadata(self):
        for role,parts in (("client",121),("server",107)):
            p=profile.baseline("768999")["roles"][role]
            self.assertEqual(p["parts"],parts)
            self.assertEqual(sum(s[-1] for s in p["sites"]),parts)
        self.assertTrue(profile.delta(self.db,"768736","768999")["layout_changes"])
        self.assertEqual(profile.delta(self.db,"768999","768999")["review"],[])
        self.assertFalse(profile.delta(self.db,"768999","future")["authorised"])

    def test_truncated_receipts(self):
        for data in ("","PLAN17 begin 768999 server\nPLAN17 end 1 121",
                     "PLAN17 begin 768999 client\nPLAN17 begin 768999 client",
                     "PLAN17 end -1 0","PLAN17 item test 10 1 0 1 1"):
            with self.assertRaises(ValueError):audit.parse_receipt(data)

    def test_partial_image(self):
        for b in (b"MZ",b"MZ"+bytes(99)):
            with self.assertRaises(ValueError):audit.Image(b)

    def test_copied_instruction(self):
        md=audit.decoder()
        self.assertEqual(len(audit.instructions(md,bytes.fromhex("554889e590"),True)),3)
        for s in ("554889","e800000000","eb00","488b0500000000",
                  "c3","ff6030","488b01ff6040","488b01ff603090"):
            with self.assertRaises(ValueError):audit.instructions(md,bytes.fromhex(s),True)

    def test_short_receipt(self):
        for text in ("PLAN17 ", "PLAN17 begin 768999 client\nPLAN17 end",
                     "PLAN17 begin 768999 invalid","100 kernel/preflight checks, 0 failed"):
            with self.assertRaises(ValueError):audit.parse_receipt(text)

    def test_clipped_plan(self):
        stub=type("Bytes",(),{"span":lambda obj,x,y,code:bytes([0x90])*y})()
        seen=["sj_srv_install_detour_masked",100,5,0,5,1]
        for bad in ([seen,seen],[seen[:-1]+[2]],[["unknown",100,7,0,7,1]]):
            with self.assertRaises(ValueError):audit.validate_image(stub,{"sites":bad,"parts":2})


class Shutdown(unittest.TestCase):
    def setUp(self):
        self.rc=dict(code=0,forced=False,focus=0)
        self.text="\n".join("[00:00:02]: "+s for s in (
            "[FL8_READY] true true 42 function","c_shutdown false",
            "lua_close took 0.1 seconds","CurlRequestManager::ClientThread::Main() complete",
            "Shutting down"))

    def test_shutdown_order(self):
        self.assertTrue(trip.exit_proof("Master",self.text,self.rc)["ordered_shutdown"])
        for label in ("Shutting down","c_shutdown false","lua_close took","[FL8_READY]",
                      "CurlRequestManager::ClientThread::Main() complete"):
            with self.assertRaises(ValueError):
                trip.exit_proof("Caves",self.text.replace(label,"RemoteCommandInput: "+label),self.rc)
        with self.assertRaises(ValueError):
            trip.exit_proof("Master","LUA ERROR\n"+self.text,self.rc)
        with self.assertRaises(ValueError):
            trip.exit_proof("Client",self.text,self.rc)

    def test_shutdown_exitcode(self):
        for item in (dict(code=0xc0000409),dict(forced=True),dict(focus=1)):
            with self.assertRaises(ValueError):trip.exit_proof("Master",self.text,{**self.rc,**item})

    def test_timing(self):
        stamp="[00:00:00]: "
        events=["[FL8] MENU ms=11.0 x=2","[FL8] HUD 1 ms=20.0",
            "[FastJump] P6 target=cave read=1 validate=1 init=1 connect=8500",
            "[FL8] HUD 2 ms=20881.0","[FastJump] P6 target=forest read=1 validate=1 init=1 connect=1",
            "[FL8] HUD 3 ms=21000.0"]
        text="\n".join(stamp+line for line in events)
        master=stamp+"[FL8_MOVE] true 30.0"
        cave=stamp+"[FL8_MOVE] true 20900.0"
        self.assertEqual(trip.timings(text,master,cave)["down_ms"],20851.0)
        for bad in (text.replace("HUD 2","HUD 1"),text.replace("11.0","20.1"),
                    text.replace("cave","forest"),text.replace("8500","nan"),
                    text.replace("8500","30000"),text.replace("read=","irrelevant=")):
            with self.assertRaises(ValueError):trip.timings(bad,master,cave)
        for bad in ("",cave,master+"\n"+master,master.replace("[FL8_MOVE]","RemoteCommandInput: [FL8_MOVE]")):
            with self.assertRaises(ValueError):trip.timings(text,bad,cave)

    def test_missing_entity_evidence(self):
        with self.assertRaises(ValueError):trip.component_proof("",True)
        with self.assertRaises(ValueError):
            trip.component_proof("[00:00:00]: RemoteCommandInput: [FL17_COMP] "+trip.COMPONENTS,False)


if __name__=="__main__":
    unittest.main(verbosity=2)
