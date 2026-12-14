    if elapsed>=next_audit and next_audit<60 then
        local prefix="after"..next_audit
        TEST.Metric(prefix.."_elapsed",elapsed)
        TEST.Metric(prefix.."_progress",now-starttick)
        audit(prefix)
        next_audit=next_audit+10
    end
