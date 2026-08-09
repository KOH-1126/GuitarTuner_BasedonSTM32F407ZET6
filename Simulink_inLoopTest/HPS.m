function y = HPS(u)
L = length(u);
for i = 1:L/2
    for j = 2:4
        if j*i > L
            break;
        end

        u(i) = u(i) + u(i*j);
    end
end
y = u;
