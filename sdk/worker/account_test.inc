    const std::string resume="RESUME "+mf::drive::hex("synthetic_123");
    const std::string timedResume="RESUME-TIMED "+mf::drive::hex("synthetic_123");
    const std::string foregroundResume=std::string(mf::account::foregroundResume)+mf::drive::hex("synthetic_123");
    {
        Mock b;
        IO io{{timedResume,"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(b.treeTimeoutSeconds==mf::account::foregroundTreeTimeoutSeconds);
        assert(io.output.find("READY\nRESUME-AUTHENTICATED\nRESUME-TIMING ")==0);
        assert(io.output.find("\nACTIVE\nREVOKED\n")!=std::string::npos);
        assert(io.output.find("synthetic")==std::string::npos);
    }
    {
        Mock b;b.fetchOk=false;
        IO io{{timedResume},{},0};
        assert(mf::live::serve(b,io)==5 && !b.logged && b.revokeCalls==0);
        assert(b.treeTimeoutSeconds==mf::account::foregroundTreeTimeoutSeconds);
        assert(io.output.find("READY\nRESUME-AUTHENTICATED\nRESUME-TIMING ")==0);
        assert(io.output.find("\nRESUME-TREE-UNAVAILABLE\n")!=std::string::npos);
    }
    {
        Mock b;
        IO io{{foregroundResume,"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(b.treeTimeoutSeconds==mf::account::foregroundTreeTimeoutSeconds);
        assert(io.output=="READY\nRESUME-AUTHENTICATED\nACTIVE\nREVOKED\n");
    }
    {
        Mock b;b.resumeOk=false;
        IO io{{timedResume},{},0};
        assert(mf::live::serve(b,io)==5 && !b.logged);
        assert(io.output.find("READY\nRESUME-TIMING ")==0);
        assert(io.output.find(" 0\nRESUME-EXPIRED\n")!=std::string::npos);
    }
    {
        Mock b;
        b.deferAccountDetails=true;
        IO io{{resume,"ACCOUNT-IDENTITY","BROWSE ROOT 0 NAME","ACCOUNT","BROWSE ROOT 0 NAME","ACCOUNT","SESSION"},{},0};
        assert(mf::live::serve(b,io)==0&&!b.logged);
        assert(io.output.find("READY\nACTIVE\n"+mf::account::encodeIdentity("fixture")+"DRIVE|")==0);
        assert(io.output.find("ACCOUNT-PENDING\nDRIVE|")!=std::string::npos && b.listCalls==2);
        auto a=io.output.find("ACCOUNT|"),end=io.output.find('\n',a);
        mf::account::Details info;
        assert(a!=std::string::npos&&mf::account::decode(io.output.substr(a,end-a+1),info)&&
               info.used==123&&info.capacity==456&&info.plan==1);
        a=io.output.find("SESSION ");end=io.output.find('\n',a);
        std::string token;
        assert(a!=std::string::npos&&mf::account::tokenFrame(io.output.substr(a,end-a+1),token)&&token=="synthetic_123");
    }
    {Mock b;IO io{{resume,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&!b.logged&&b.revokeCalls==1);}
    {Mock b;b.suspendOk=false;IO io{{resume,"SESSION"},{},0};assert(mf::live::serve(b,io)==6&&b.logged&&io.output=="READY\nACTIVE\nSESSION-ERROR\n");}
    {Mock b;b.resumeOk=false;IO io{{resume},{},0};assert(mf::live::serve(b,io)==5&&!b.logged&&io.output=="READY\nRESUME-EXPIRED\n");}
    {
        Mock b;
        b.fetchOk=false;
        IO io{{resume},{},0};
        assert(mf::live::serve(b,io)==5&&!b.logged&&b.revokeCalls==0);
        assert(b.treeTimeoutSeconds==60);
        assert(io.output=="READY\nRESUME-UNAVAILABLE\n");
    }
    {
        Mock b;
        b.accountDetailsOk=false;
        IO io{{resume,"ACCOUNT-IDENTITY","ACCOUNT","SESSION"},{},0};
        assert(mf::live::serve(b,io)==0&&!b.logged);
        const auto frame=mf::account::encodeIdentity("fixture");
        assert(io.output.find("ACTIVE\n"+frame+"ACCOUNT-ERROR\nSESSION ")!=std::string::npos);
        std::string identity;
        assert(mf::account::decodeIdentity(frame,identity)&&identity=="fixture");
        assert(!mf::account::decodeIdentity("ACCOUNT-ID|00\n",identity));
        assert(!mf::account::decodeIdentity("ACCOUNT-ID|66697874757265\nTRAIL\n",identity));
    }
    {
        mf::account::Details details;
        assert(mf::account::decode("ACCOUNT|61|62|1|2|3|4|5|6\n",details));
        assert(details.subscriptions.empty()&&details.expiration==0);
        details.expiration=1800000000;
        mf::account::Subscription item;
        item.plan=1;
        item.status=1;
        item.renewal=1799999999;
        item.gateway=3;
        item.method="Google Play";
        item.cycle="1 M";
        item.trial=true;
        details.subscriptions.push_back(item);
        const auto encoded=mf::account::encode(details);
        mf::account::Details decoded;
        assert(mf::account::decode(encoded,decoded)&&decoded.expiration==details.expiration);
        assert(decoded.subscriptions.size()==1&&decoded.subscriptions[0].method==item.method&&
               decoded.subscriptions[0].renewal==item.renewal&&decoded.subscriptions[0].trial);
        assert(!mf::account::decode(encoded.substr(0,encoded.size()-2)+"9\n",decoded));
    }
    for(auto cmd:{"ACCOUNT","SESSION","RESUME 00","RESUME 2f","RESUME 0a","RESUME 616 extra"}){Mock b;IO io{{cmd},{},0};assert(mf::live::serve(b,io)!=0&&!b.logged);}
    {std::string token;assert(!mf::account::tokenFrame("SESSION 00\n",token)&&!mf::account::tokenFrame("SESSION 2f\n",token));}
    {mf::drive::Page p;p.id="0000000000000001";p.parent="-";p.name="Cloud";p.total=1;p.entries.emplace_back("0000000000000003","Documents",true,0);auto& e=p.entries.back();e.metadata=true;e.modified=1700000000;e.folders=3;e.files=7;e.favourite=true;
     mf::drive::Page q;assert(mf::drive::decode(mf::drive::encode(p),q)&&q.entries[0].metadata&&q.entries[0].files==7&&q.entries[0].favourite);e.files=mf::drive::maxCount+1;assert(!mf::drive::valid(p));}

